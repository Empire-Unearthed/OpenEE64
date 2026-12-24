// EEModEvents: the moments of the game a mod can act on, its hooks (new, not in the original game).
//
// The game announces an event at the place it happens, and the running mods that asked to hear of it are called, in
// load order (a mod's handlers in the order it asked). A script asks with ee.on, a native module through its host
// (ee/EEModNative.h, EEModHost::mOn), each naming the event:
//
//     ee.on("unit_killed", function(unit, killer) ... end)
//     inHost->mOn(inMod, "unit_killed", (EEModFunction)&MyUnitKilled)
//
// Every event there is stands in ONE table, kModEvents (Mods/EEModEvents.cpp), with what it means and what its
// handler is given; a name that is not in it is an error where the mod asks. A line of the game's own code that
// announces an event is an opening in that code: it carries a `// DEVIATION` mark naming the event, one line for each
// event, and the event has its own entry in DEVIATIONS.md under "Hooks". tools/mod_events.py checks with every build
// that the table, kModEventID, the announcing lines and that section agree.
//
// Three kinds of event:
//   - a notification: something happened (a unit was placed, a shot fired). The handler is told; what it answers is
//     not asked.
//   - a question: the game asks for a value as it computes it (a hit's damage, a tech's cost). The handler is given
//     the game's own answer, or the answer of the handler before it, and gives back its own, which the game takes.
//   - presentation: a question or a notification of the drawing or the interface (a unit's opacity, the command
//     buttons). Its handler changes only what one player sees: it is handed the units as const and writes nothing
//     of the game's.
//
// What a handler keeps beyond its call goes in the saved property store (ee/EEModProperties.h), which is saved with
// the game and counted in its sync checksum. A script's handler writes no global: once the mod's scripts have run,
// its globals stay as they left them, and a global written from any handler is an error that names the store
// (Mods/EEModScript.cpp). A handler that is not the simulation's (the presentation's; tech_cost's, can_afford's and
// can_convert's, which the interface asks too for the buttons and the pointer; lobby_key_needed's) writes nothing of
// the store either (EEModIsOutsideSimulation).
//
// What a script's handler may call: a table read (a thing's fields, kind:rows(), find, count, ee.epochs.bronze), the
// saved property store read and written (ee.properties, the simulation's handlers alone writing it), a player's
// civilization and technologies read and changed (ee.player, ee/EEModPlayers.h: a simulation mod's simulation handlers
// alone changing them), ee.setting, ee.log (print), ee.mods.active, ee.game.kind and ee.mod's id, name, version and
// folder. What is this machine's alone (ee.store, ee.machine, ee.net, ee.sound.statistics) also from a handler that is
// not the simulation's (lobby_key_needed's, the presentation's), but never from tech_cost's, can_afford's or
// can_convert's, whose answers the simulation takes too. The rest is taken only while the mod's scripts first run, and
// from a handler is an error: ee.on, ee.properties' declaration, a table written or a thing made, ee.text,
// ee.epochs.add, ee.camera_shape, ee.include, ee.mod.use (Mods/EEModScript.cpp).
//
// A known gap, still open: a script's presentation handler runs in its mod's one script state, the same as its
// simulation handlers, on the watching player's machine alone. The global rule stops a value passed through a global,
// but not through a table a global holds (an entry written into it) or a local of the script's files (an upvalue): a
// value kept so by unit_opacity, command_buttons, or tech_cost, can_afford and can_convert asked from the interface,
// can still be read by the same mod's simulation handlers (damage_dealt, say), and the players' games then differ. A
// mod must not do it; nothing refuses it until the presentation handlers get a script state of their own. Only a
// native handler is held to it, by const.
//
// A script's handler is given numbers: a unit as its id (mUnitID), a player as its number (mPlayerID), a tech or an
// epoch as its id; nil for no unit; a scale as a number, a yes / no as true or false. A question's handler returns
// its answer (a number; payment, can_afford and can_convert: true or false); one that returns nothing leaves the
// answer as it was. An answer the question does not take is refused, logged
// (Mods\mods.log) and leaves the answer as it was too: one of another type (a text of digits among them), a fraction
// where a whole number is asked, a whole number outside -2147483648 .. 2147483647 (the game's long as the original
// has it, on every platform), a number outside the range of a float, infinite or not a number (NaN). A native
// module's handler is the event's function type below, handed to mOn as an EEModFunction, and is given the game's
// objects.
//
// No notification is announced while a saved game loads (gLoadingSavedGame), so its handler never meets a half-loaded
// game. The game sets the flag while a scenario or a campaign's scenario loads too (players_created is not heard for
// one). What a mod hears around a load is the game's flow: game_started or game_loaded, exactly one of the two for
// every game that begins, where its load is over and the flag false again; game_saving before a game is written;
// tick_end after each tick.
//
// A question is asked during the load too: its answer is part of the value the game computes, and the value has
// to be the mod's whenever the game computes it. That the load never computes a tech's cost (EETechTreeNode::GetCost,
// tech_cost) or a hit's damage (EEUnitClass::ApplyHit, damage_dealt) cannot be shown: GetCost is asked by the AI,
// the interface and the payments, and the load runs the world's start and its tech trees' research under the flag.
// So a question's handler may meet a half-loaded game: it reads only what it is given. Without a handler the place
// asks nothing (its list is empty) and the game's own value stands, as before.
// Without a handler an event costs the place that announces it one test: its list here is empty (NULL).
#ifndef EE_MODEVENTS_H
#define EE_MODEVENTS_H

#include <string>

#include "ee/EEModData.h"

class EEAction;
class EEComplexUnit;
class EEMod;
class EESEGamePage;
class EESEUnit;
class EEUIFScenarioEditor;
class EEUIFSEElevation;
class EEUIFSEMap;
class EEUIFSETerrain;
class GE2DPoint;
class UIForm;
class EEPlayer;
class EETechTreeNode;
class EEUIFMGMainGroup;
class EEUnit;

struct EEModEvent {
    const char* mName;                      // lower case, words joined by '_', the area first: "lobby_key_needed"
    const char* mArguments;                 // what a handler is given, and gives back ("unit, damage -> damage")
    const char* mDescription;               // when it happens and what a handler is for (the modders' documentation)
};

// The events by their place in kModEvents: the name's words, capitalised, after kModEvent
enum EEModEventID {
    kModEventLobbyKeyNeeded,
    kModEventUnitPlaced,
    kModEventUnitCompleted,
    kModEventUnitRemoved,
    kModEventUnitKilled,
    kModEventUnitDamaged,
    kModEventUnitConverted,
    kModEventUnitActionChanged,
    kModEventResearchQueued,
    kModEventResearchCancelled,
    kModEventResearchCompleted,
    kModEventEpochAdvanced,
    kModEventShotFired,
    kModEventProjectileHit,
    kModEventCargoLoaded,
    kModEventCargoUnloaded,
    kModEventPlayersCreated,
    kModEventCivilizationApplied,
    kModEventPlayerTick,
    kModEventDamageDealt,
    kModEventConversionChance,
    kModEventTechCost,
    kModEventPayment,
    kModEventUnitOpacity,
    kModEventCommandButtons,
    kModEventCanGather,
    kModEventCanAfford,
    kModEventCanConvert,
    kModEventUnitActionChanging,
    kModEventEditorGamePageMade,
    kModEventEditorGamePageLoaded,
    kModEventEditorGamePageSaved,
    kModEventEditorGamePageClosed,
    kModEventGameStarted,
    kModEventGameLoaded,
    kModEventGameSaving,
    kModEventTickEnd,
    kModEventAgeGate,
    kModEventEditorMapMade,
    kModEventEditorMapClosed,
    kModEventEditorElevationMade,
    kModEventEditorElevationClosed,
    kModEventEditorTerrainMade,
    kModEventEditorTerrainClosed,
    kModEventEditorUnitsMade,
    kModEventEditorUnitsClosed,
    kModEventEditorUnitsUpdate,
    kModEventEditorMade,
    kModEventEditorUnitListed,
    kModEventEditorCreateMap,
    kModEventSelectionCard,
    kModEventSelectionCardNumber,
    kModEventProductionNumber,
    kModEventCommandMarker,
    kModEventUnitLimitStep,
    kModEventCanBuyCivAttribute,
    kModEventEditorCanPlace,
    kModEventEditorPaintTile,
    kModEventEditorRightDrag,
    kModEventEditorAction,
    kModEventCameraFollowEnds,
    kModEventCameraPitch,
    kModEventFrameShown,
    kModEventInterfaceInput,
    kModEventInterfaceOverlay,
    kModEventCount
};

extern const EEModEvent kModEvents[kModEventCount];

// An event by its name -> NULL when there is none
const EEModEvent* EEModFindEvent(const char* inName);

// A native module's handler, as mOn takes it: the event's own function type (below), cast
typedef void (*EEModFunction)();

// One handler of an event: a native module's function, or a script's
struct EEModHandler {
    EEModHandler* mNext;                    // the next in load order
    std::string mModID;                     // the mod that asked
    EEModFunction mFunction;                // a native module's (the event's own type), NULL for a script's
    void* mState;                           // a script's: its mod's script state (Mods/EEModScript.cpp)
    int mReference;                         // a script's: its function in that state's registry
};

// Each event's handlers, in load order: NULL when no running mod listens
extern EE_DATA EEModHandler* gModHandlers[kModEventCount];

// A handler added to the event inName for inMod, after the handlers of the mods before it and its own: a native
// module's inFunction, or a script's (inState, inReference) -> false when there is no such event
bool EEModAddHandler(const EEMod& inMod, const char* inName, EEModFunction inFunction, void* inState, int inReference);
// Every handler of the mod inModID dropped (its mod is left out of this start: EEModManager::LeaveOut, a failed script)
void EEModDropHandlers(const std::string& inModID);
// Every script's handler dropped (the script states are about to close: Mods/EEModScript.cpp)
void EEModDropScriptHandlers();

// Whether a handler that is not the simulation's runs on this thread: one of unit_opacity, command_buttons, can_gather,
// selection_card, selection_card_number, production_number, unit_limit_step, camera_follow_ends, camera_pitch,
// frame_shown, the scenario editor's events (editor_map_made .. editor_create_map, editor_can_place .. editor_action),
// tech_cost, can_afford, can_convert, age_gate or lobby_key_needed (what it writes of the saved property store is
// refused: ee/EEModProperties.h; a script's handler may use ee.store, ee.machine and ee.net only then, never
// tech_cost's, can_afford's or can_convert's: Mods/EEModScript.cpp)
bool EEModIsOutsideSimulation();
// A handler that is not the simulation's counted on this thread while one of these is in scope (left the same way when
// a handler throws): the events above, and ee.ui's (ee/EEModUI.h)
struct EEModOutsideSimulation {
    EEModOutsideSimulation();
    ~EEModOutsideSimulation();
};
// Whether the scenario editor is open: no game runs, and its players and their technologies are the scenario's
bool EEModIsInScenarioEditor();
// Whether the scenario editor has its world open to edit it: open, and not testing its scenario (a test is a game)
bool EEModIsEditingScenario();
// Whether the event inName's handlers run outside the simulation while the simulation takes their answers too: the
// interface asks them as well (tech_cost, can_afford, can_convert, age_gate)
bool EEModIsAskedBySimulationToo(const char* inName);
// Whether the event inName is one of the scenario editor's (editor_map_made .. editor_create_map, editor_can_place ..
// editor_action; not the game page's): its script handlers may change the screens as ee.ui.on's do
// (Mods/EEModScript.cpp)
bool EEModIsEditorEvent(const char* inName);

// Announces an event its handlers are given nothing for (lobby_key_needed, players_created, the game's flow:
// game_started, game_loaded, game_saving, tick_end): the running mods' handlers of it are called -> how many were
// called; 0 for an event that has arguments. A handler that fails is logged (Mods\mods.log) and the rest still run.
unsigned long EEModFireEvent(const char* inName);

// The native module's function of each event (what EEModHandler::mFunction is, cast back) and the game's call that
// announces it, at the place the event's DEVIATIONS.md entry names. The game calls these only when the event's list
// is not empty (gModHandlers; the scenario editor's made and closed ones also when a script declared something for the
// editor: EEModUIHasEditorDeclarations). A question's call gives back the answer the handlers left.
typedef void (*EEModLobbyKeyNeededFunction)();
typedef void (*EEModUnitPlacedFunction)(EEUnit* inUnit);
typedef void (*EEModUnitCompletedFunction)(EEComplexUnit* inUnit);
typedef void (*EEModUnitRemovedFunction)(EEUnit* inUnit);
typedef void (*EEModUnitKilledFunction)(EEComplexUnit* inUnit, EEComplexUnit* inKiller);
typedef void (*EEModUnitDamagedFunction)(EEUnit* inUnit, EEUnit* inAttacker, long inDamage);
typedef void (*EEModUnitConvertedFunction)(EEComplexUnit* inUnit, EEComplexUnit* inNewUnit);
typedef void (*EEModUnitActionChangedFunction)(EEComplexUnit* inUnit, long inAction);
typedef void (*EEModResearchQueuedFunction)(EEComplexUnit* inUnit, long inTechnology);
typedef void (*EEModResearchCancelledFunction)(EEComplexUnit* inUnit, long inTechnology);
typedef void (*EEModResearchCompletedFunction)(EEPlayer* inPlayer, long inTechnology);
typedef void (*EEModEpochAdvancedFunction)(EEPlayer* inPlayer, long inEpoch);
typedef void (*EEModShotFiredFunction)(EEComplexUnit* inUnit, EEUnit* inTarget);
typedef void (*EEModProjectileHitFunction)(EEComplexUnit* inProjectile);
typedef void (*EEModCargoLoadedFunction)(EEComplexUnit* inContainer, EEComplexUnit* inCargo);
typedef void (*EEModCargoUnloadedFunction)(EEComplexUnit* inContainer, EEComplexUnit* inCargo);
typedef void (*EEModPlayersCreatedFunction)();
typedef void (*EEModCivilizationAppliedFunction)(EEPlayer* inPlayer);
typedef void (*EEModPlayerTickFunction)(EEPlayer* inPlayer);
typedef long (*EEModDamageDealtFunction)(EEComplexUnit* inUnit, EEUnit* inTarget, long inDamage);
typedef double (*EEModConversionChanceFunction)(EEComplexUnit* inPriest, EEComplexUnit* inTarget, double inChance);
typedef long (*EEModTechCostFunction)(EETechTreeNode* inTechnology, long inResource, long inUnitClass, long inCost);
typedef bool (*EEModPaymentFunction)(EEPlayer* inPlayer, EETechTreeNode* inTechnology, long inUnitType,
                                     float inFraction, bool inIsPaid);
typedef float (*EEModUnitOpacityFunction)(const EEUnit* inUnit, float inOpacity);
typedef void (*EEModCommandButtonsFunction)(EEUIFMGMainGroup* inGroup, const EEUnit* inUnit);
typedef bool (*EEModCanGatherFunction)(const EEPlayer* inPlayer, const EEUnit* inTarget, bool inCanGather);
// (inOneResource: the test of one resource alone, CanAffordSingleResource, whose scale is 1; else of every resource
// at the scale, CanAffordScaled)
typedef bool (*EEModCanAffordFunction)(EEPlayer* inPlayer, EETechTreeNode* inTechnology, long inUnitClass, float inScale,
                                       long inCount, bool inOneResource, bool inCanAfford);
// (outShielded: the caller's answer that the target is shielded; a handler that answers yes sets it as the game would:
// the target's shield effect, when neither unit is cyber)
typedef bool (*EEModCanConvertFunction)(EEComplexUnit* inPriest, EEComplexUnit* inTarget, bool& outShielded,
                                        bool inCanConvert);
typedef void (*EEModUnitActionChangingFunction)(EEComplexUnit* inUnit, long inAction, long inNewAction);
// The scenario editor's game page (its options of a scenario: ee/EESEPlayerControls.h). A native module adds an
// option of its own to the page with the four: made (its control created on inForm at the index ioIndex, which it
// raises by one for each control, in the page's control group, 8; ioPlace: the free place below the page's last
// check box, each of which is 175 x 20 with 5 between, which it moves down past what it added, so that the next
// mod's control comes below it), loaded (its control set from the scenario), saved (the scenario set from its
// control) and closed (its control deleted: the page deletes its own, not a module's)
typedef void (*EEModEditorGamePageMadeFunction)(EESEGamePage* inPage, UIForm* inForm, unsigned long& ioIndex,
                                                GE2DPoint& ioPlace);
typedef void (*EEModEditorGamePageFunction)(EESEGamePage* inPage);
// The scenario editor (ee/EEUIFScenarioEditor.h). Its tabs' made events come at the end of the editor's constructor,
// every tab and every control of the game's own made, in the order map, elevation, terrain, units, then editor_made;
// their closed events at the start of its destructor, units first. Each moment walks the running mods in load order
// (the closed ones in reverse): for each mod, what its scripts declared for the moment is made first (ee.ui.editor_row,
// editor_control in the tabs' made events; editor_key and ee.ui.on on editor controls in editor_made: ee/EEModUI.h),
// then its handlers run. Rows, places in them or beside a control and a mod's controls are given only in the tabs'
// made events, keys and control events only in editor_made (the editor refuses and logs them at another time), so
// that the mods' things stack in load order. A made handler creates its controls at the index
// ioIndex (UIControl's constructor), which it raises by one for each, and adds them with EEUIFScenarioEditor::
// AddModControl; its closed handler deletes them, after the editor took them from the form and from its names just
// before that mod's turn (a script's are the editor's to delete). The script handlers of these events may change the
// screens as ee.ui.on's do (ee.ui.show, ee.ui.text, ...). None of it is the simulation's. A script's side:
// ee/EEModUI.h, "the scenario editor". A native module's (its EEMod is the one its EEModMain was given, kept for its
// handlers):
//
//     static const EEMod* sMod;            // EEModMain: sMod = &inMod; then inHost->mOn(inMod, "editor_units_made",
//     static UICheckBox* sOnlyMine;        //     (EEModFunction)&MyUnitsMade), and the same for the others below
//
//     static void MyUnitsMade(EESEUnit* inPanel, EEUIFScenarioEditor* inEditor, unsigned long& ioIndex)
//     {
//         const unsigned long theRow = inEditor->AddBandRow(*sMod, "Tools", kEditorTabUnits, 18.0f, 4.0f);
//         sOnlyMine = new UICheckBox(inEditor->NewControlID(), UWideString("Only mine"),
//                                    inEditor->GetTabFont(kEditorTabUnits), GERectangle(GE2DPoint(0, 0), 140, 18),
//                                    inEditor, ioIndex, 0, false);
//         if (theRow == kSENoBandRow || !inEditor->FlowInBandRow(kEditorTabUnits, theRow, sOnlyMine, 4.0f)
//             || !inEditor->AddModControl(*sMod, "OnlyMine", sOnlyMine, kEditorTabUnits)) {
//             delete sOnlyMine;            // refused (logged): never on the form
//             sOnlyMine = NULL;
//             return;
//         }
//         ioIndex++;
//     }
//     static void MyUnitsClosed(EESEUnit* inPanel, EEUIFScenarioEditor* inEditor)
//     {
//         delete sOnlyMine;                // the editor took it from the form already
//         sOnlyMine = NULL;
//     }
//     static void MyEditorMade(EEUIFScenarioEditor* inEditor, unsigned long& ioIndex)
//     {
//         // (a UIEvent of the module's; the form takes over the reference: the event deleted with the editor)
//         inEditor->AddModHotKey(kKeyF9, kKeyControl, kKeyNone, kKeyNone, new MyToggleEvent, NULL, NULL);
//         if (sOnlyMine != NULL)
//             inEditor->AddTriggerEvent(sOnlyMine, kControlTriggerChecked, new MyRefillEvent);
//         // (the editor's own control by its role name, another mod's as "modid:Name")
//         inEditor->AddTriggerEvent(inEditor->FindModControl(*sMod, "map.random_map"), kControlTriggerButtonUp,
//                                   new MyRandomMapEvent);
//     }
//     static bool MyUnitListed(long inUnitClass, long inPalette, long inOwner, bool inListed)
//     {
//         return inListed && (sOnlyMine == NULL || !sOnlyMine->GetIsChecked() || inOwner == 1);
//     }
//     static bool MyCreateMap(EEUIFSEMap* inPanel, long inKind, long inSize, bool inCreate)
//     {
//         if (inSize < 6)
//             return inCreate;             // the game's own sizes
//         // ... ask the player; once answered, EEModResumeEditorCreateMap(*sMod) makes the map (or the mods after)
//         return false;
//     }
//
// The map tab's sizes past the game's six are the mods' (ee/EEModMapSizes.h: EEModHost::mAddMapSize, from EEModMain).
typedef void (*EEModEditorMapMadeFunction)(EEUIFSEMap* inPanel, EEUIFScenarioEditor* inEditor, unsigned long& ioIndex);
typedef void (*EEModEditorMapFunction)(EEUIFSEMap* inPanel, EEUIFScenarioEditor* inEditor);
typedef void (*EEModEditorElevationMadeFunction)(EEUIFSEElevation* inPanel, EEUIFScenarioEditor* inEditor,
                                                 unsigned long& ioIndex);
typedef void (*EEModEditorElevationFunction)(EEUIFSEElevation* inPanel, EEUIFScenarioEditor* inEditor);
typedef void (*EEModEditorTerrainMadeFunction)(EEUIFSETerrain* inPanel, EEUIFScenarioEditor* inEditor,
                                               unsigned long& ioIndex);
typedef void (*EEModEditorTerrainFunction)(EEUIFSETerrain* inPanel, EEUIFScenarioEditor* inEditor);
typedef void (*EEModEditorUnitsMadeFunction)(EESEUnit* inPanel, EEUIFScenarioEditor* inEditor, unsigned long& ioIndex);
// (closed, and editor_units_update: every frame the unit tab is shown, after it laid its pane out; inPanel->mPlacing
// says whether a unit type, a wall or a gate is being placed)
typedef void (*EEModEditorUnitsFunction)(EESEUnit* inPanel, EEUIFScenarioEditor* inEditor);
typedef void (*EEModEditorMadeFunction)(EEUIFScenarioEditor* inEditor, unsigned long& ioIndex);
// (inPalette: kUnitPalette*, ee/EEScenarioEditorIDs.h; inOwner: 0 World, 1 Players; inListed: the answer so far)
typedef bool (*EEModEditorUnitListedFunction)(long inUnitClass, long inPalette, long inOwner, bool inListed);
// (inKind: 0 blank, 1 random, 2 random with the typed seed; inSize: the size list's line, past 5 a mod's; inCreate:
// the answer so far -> false holds the map: the mod lets it go later with EEModResumeEditorCreateMap)
typedef bool (*EEModEditorCreateMapFunction)(EEUIFSEMap* inPanel, long inKind, long inSize, bool inCreate);
// The game's flow: each is given nothing (the world is gWorld, the tick's time gPhysics->mGameTime)
typedef void (*EEModGameStartedFunction)();
typedef void (*EEModGameLoadedFunction)();
typedef void (*EEModGameSavingFunction)();
typedef void (*EEModTickEndFunction)();
// (inGated: true, the game's own answer: the technology's age is the player's next one or later)
typedef bool (*EEModAgeGateFunction)(EETechTreeNode* inTechnology, bool inGated);
// The events below, a script's side (each ee.on while its scripts first run; a question's handler returns its answer,
// nothing leaving the answer so far):
//
//     ee.on("selection_card", function(unit, unit_class, family, category, card)
//         return unit_class                -- one card for the selected units of each class
//     end)
//     ee.on("selection_card_number", function(unit, count, number) return count end)   -- 1 shown too
//     ee.on("production_number", function(unit, technology, queued, making, number)
//         if making then return queued + 1 end   -- the one being made counted
//     end)
//     ee.on("command_marker", function(unit, command, shown) return shown or command == 0 end)
//     ee.on("unit_limit_step", function(limit, step) if limit >= 1000 then return 250 end end)
//     ee.on("can_buy_civ_attribute", function(player, civ_attribute, can_buy)
//         if ee.game.kind == "random_map" and civ_attribute == 30 then return false end
//     end)
//     ee.on("editor_can_place", function(unit_class, player, x, y, can_place) return can_place and x > 10 end)
//     ee.on("editor_paint_tile", function(x, y, height, slope, cliff, paint) return paint and not cliff end)
//     ee.on("editor_action", function(kind, done)
//         if kind == ee.editor_actions.paint_terrain and not done then
//             -- keep the ground the stroke will change, for an undo of the mod's
//         end
//     end)
//     ee.on("camera_follow_ends", function(unit, ends) return false end)   -- a press keeps the follow
//     ee.on("camera_pitch", function(zoom, mode, pitch) if mode == 0 then return pitch * 1.2 end end)
//     local frames, time = 0, 0
//     ee.on("frame_shown", function(milliseconds) frames, time = frames + 1, time + milliseconds end)
//
// A native module's, each registered from its EEModMain with inHost->mOn(inMod, "selection_card",
// (EEModFunction)&MyCard) and the same for the others:
//
//     static long MyCard(const EEComplexUnit* inUnit, long inUnitClass, long inFamily, long inCategory, long inCard)
//     {
//         return inUnitClass;
//     }
//     static bool MyCanBuy(long inPlayer, long inAttribute, bool inCanBuy)
//     {
//         unsigned long theCategory;
//         unsigned long theLevel;
//         gCivilizationManager.SplitAttribute((unsigned short)inAttribute, &theCategory, &theLevel);
//         return inCanBuy && theCategory != 30;
//     }
//     static void MyEditorAction(EEAction* inAction, long inKind, bool inDone)
//     {
//         if (inKind == kModEditorActionPaintTerrain && !inDone)
//             ...;                         // the stroke is inAction: static_cast<EESEAPaintTerrain*>(inAction)
//     }
//     static float MyPitch(float inZoom, long inMode, float inPitch)
//     {
//         return inMode == 0 ? inPitch * 1.2f : inPitch;
//     }
//
// The unit bar's cards and the production buttons' numbers (presentation). selection_card: inCard the answer so far
// (-1, the game's: a card of the unit's own); a number 0 or more puts the unit on the card of the units the same
// handler gave that number. selection_card_number: inUnit the card's first unit, inCount its units, inNumber the answer
// so far (inCount when 2 or more, else -1: no number). production_number: inUnit the panel's unit, inQueued the entries
// of inTechnology in its queue (the one being made is not among them), inMaking whether it makes inTechnology now,
// inNumber the answer so far (inQueued when above 0, else -1: no number)
typedef long (*EEModSelectionCardFunction)(const EEComplexUnit* inUnit, long inUnitClass, long inFamily,
                                           long inCategory, long inCard);
typedef long (*EEModSelectionCardNumberFunction)(const EEComplexUnit* inUnit, long inCount, long inNumber);
typedef long (*EEModProductionNumberFunction)(const EEComplexUnit* inUnit, long inTechnology, long inQueued,
                                              bool inMaking, long inNumber);
// (inCommand: 0 move, 1 attack, 2 target, 3 unload; inShown: the answer so far, the game's own filter of the group's
// units, EESendGroupCommand: by formation slot, or every n-th in the loose formations 6 and 7. The simulation's: the
// markers are effects every machine makes)
typedef bool (*EEModCommandMarkerFunction)(EEComplexUnit* inUnit, long inCommand, bool inShown);
// (inStep: the answer so far, the game's 50; an answer below 1 is refused, logged. The menus': not the simulation's)
typedef long (*EEModUnitLimitStepFunction)(long inLimit, long inStep);
// (inPlayer: the player's mPlayerID; inAttribute: the upgrade, its category (the civ_attribute row a script is given)
// and level as EECivilizationManager::SplitAttribute parts them; inCanBuy: the answer so far, true -> false passes it
// over. Also asked for Art of Conquest's adaptation, which then grants nothing: kModEvents' description)
typedef bool (*EEModCanBuyCivAttributeFunction)(long inPlayer, long inAttribute, bool inCanBuy);
// The scenario editor's placing, painting and actions (none of it the simulation's: the editor runs no game).
// editor_can_place: inUnitClass the ghost's, inPlayer the owner placed for, inX, inY the tile it is placed on,
// inCanPlace the answer so far (the game's) -> false refuses the place (asked only while the editor edits its world;
// the tile off the map is refused after). editor_paint_tile: a tile the terrain brush would paint, or plant the
// terrain's object on: inHeight the ground's at its middle, inSlope its highest corner less its lowest, inCliff its
// terrain type a cliff's (kTerrainCliff), inPaint the answer so far, true -> false leaves the tile as it is.
// editor_right_drag: the right drag's press point on the map and the facing the selected units were turned to
typedef bool (*EEModEditorCanPlaceFunction)(long inUnitClass, long inPlayer, long inX, long inY, bool inCanPlace);
typedef bool (*EEModEditorPaintTileFunction)(long inX, long inY, float inHeight, float inSlope, bool inCliff,
                                             bool inPaint);
typedef void (*EEModEditorRightDragFunction)(float inX, float inY, float inFacing);
// editor_action: each action the scenario editor runs (EEUserInterface::ProcessActions), before (inDone false: the
// mods in load order) and after it ran (true: in reverse, so that stacked mods nest). inKind tells the action (below),
// worked out by the game: a module's own dynamic_cast compares type information across the exe and the module, which
// the four targets' linkers keep apart; inAction is given for its members. An action a handler posts runs after this
// one, in the same loop
typedef void (*EEModEditorActionFunction)(EEAction* inAction, long inKind, bool inDone);
// The camera and the frames (presentation). camera_follow_ends: a left press of the main game's normal or camera mouse
// mode while the camera follows inUnit, inEnds the answer so far (true, the game's) -> false keeps it following.
// camera_pitch: the pitch the camera looks down at, in radians as the game's (below 0: down), for the zoom inZoom (0
// near .. 1 far; the free camera's -1 .. 1) in the camera's mode inMode (0 normal, 1 epic, 2 world: the player's
// isometric view outside the free camera and the cinematics, 3 free), inPitch the answer so far (the game's,
// EECameraControl::GetPitch). frame_shown: the milliseconds the frame before took, as the clock measured them
typedef bool (*EEModCameraFollowEndsFunction)(const EEUnit* inUnit, bool inEnds);
typedef float (*EEModCameraPitchFunction)(float inZoom, long inMode, float inPitch);
typedef void (*EEModFrameShownFunction)(float inMilliseconds);

// The scenario editor's actions as editor_action tells them (a script's ee.editor_actions, by the names below), each by
// its class exactly (typeid: a class derived from one is not of its kind); any other is kModEditorActionOther
enum EEModEditorActionKind {
    kModEditorActionOther,
    kModEditorActionPlaceUnit,              // EESEAPlaceUnit
    kModEditorActionPlaceWall,              // EESEAPlaceWall
    kModEditorActionPlaceGate,              // EESEAPlaceGate
    kModEditorActionDeleteUnits,            // EESEADeleteUnit
    kModEditorActionMoveUnits,              // EESEAMoveUnit
    kModEditorActionRotateUnits,            // EESEARotateUnits
    kModEditorActionPaintArea,              // EESEAPaintArea
    kModEditorActionPaintElevation,         // EESEAPaintElevation
    kModEditorActionPaintMountains,         // EESEAPaintMoutains
    kModEditorActionPaintTerrain,           // EESEAPaintTerrain
    kModEditorActionCreateBlankMap,         // EESEACreateBlankMap
    kModEditorActionCreateRandomMap,        // EESEACreateRandomMap
    kModEditorActionUndo,                   // EEAUndo
    kModEditorActionRedo,                   // EEARedo
    kModEditorActionQuickSaveLoad,          // EESEAQuickSaveLoad
    kModEditorActionQuickSave,              // EESEAQuickSaveScenario
    kModEditorActionSave,                   // EESEASaveScenario
    kModEditorActionTest,                   // EESEATestScenario
    kModEditorActionExit,                   // EESEAExitScenario
    kModEditorActionPlaceUnitsAt,           // EESEAPlaceUnitsAt (ee.ui.editor_place)
    kModEditorActionCount
};
// Their names, by kind: "other", "place_unit", ...
extern const char* const kModEditorActionNames[kModEditorActionCount];

void EEModAnnounceUnitPlaced(EEUnit* inUnit);
void EEModAnnounceUnitCompleted(EEComplexUnit* inUnit);
void EEModAnnounceUnitRemoved(EEUnit* inUnit);
void EEModAnnounceUnitKilled(EEComplexUnit* inUnit, EEComplexUnit* inKiller);
void EEModAnnounceUnitDamaged(EEUnit* inUnit, EEUnit* inAttacker, long inDamage);
void EEModAnnounceUnitConverted(EEComplexUnit* inUnit, EEComplexUnit* inNewUnit);
void EEModAnnounceUnitActionChanged(EEComplexUnit* inUnit, long inAction);
void EEModAnnounceResearchQueued(EEComplexUnit* inUnit, long inTechnology);
void EEModAnnounceResearchCancelled(EEComplexUnit* inUnit, long inTechnology);
void EEModAnnounceResearchCompleted(EEPlayer* inPlayer, long inTechnology);
void EEModAnnounceEpochAdvanced(EEPlayer* inPlayer, long inEpoch);
void EEModAnnounceShotFired(EEComplexUnit* inUnit, EEUnit* inTarget);
void EEModAnnounceProjectileHit(EEComplexUnit* inProjectile);
void EEModAnnounceCargoLoaded(EEComplexUnit* inContainer, EEComplexUnit* inCargo);
void EEModAnnounceCargoUnloaded(EEComplexUnit* inContainer, EEComplexUnit* inCargo);
void EEModAnnouncePlayersCreated();
// (the civilization's traits the mods declared applied first: ee/EEModCivilizations.h; the game asks
// EEModHearsCivilizationApplied before it calls)
void EEModAnnounceCivilizationApplied(EEPlayer* inPlayer);
bool EEModHearsCivilizationApplied();
// every player of the world in turn, nature (player 0) first
void EEModAnnouncePlayerTick();
long EEModAskDamageDealt(EEComplexUnit* inUnit, EEUnit* inTarget, long inDamage);
double EEModAskConversionChance(EEComplexUnit* inPriest, EEComplexUnit* inTarget, double inChance);
long EEModAskTechCost(EETechTreeNode* inTechnology, long inResource, long inUnitClass, long inCost);
bool EEModAskPayment(EEPlayer* inPlayer, EETechTreeNode* inTechnology, long inUnitType, float inFraction);
float EEModAskUnitOpacity(const EEUnit* inUnit, float inOpacity);
void EEModAnnounceCommandButtons(EEUIFMGMainGroup* inGroup, const EEUnit* inUnit);
bool EEModAskCanGather(const EEPlayer* inPlayer, const EEUnit* inTarget, bool inCanGather);
bool EEModAskCanAfford(EEPlayer* inPlayer, EETechTreeNode* inTechnology, long inUnitClass, float inScale, long inCount,
                       bool inOneResource, bool inCanAfford);
bool EEModAskCanConvert(EEComplexUnit* inPriest, EEComplexUnit* inTarget, bool& outShielded, bool inCanConvert);
// whether the technology's age still keeps it from its player (asked only when nothing else does) -> false lifts it
bool EEModAskAgeGate(EETechTreeNode* inTechnology);
// the unit's action now (EEComplexUnit::GetCommandType) and inNewAction, before the unit takes it
void EEModAnnounceUnitActionChanging(EEComplexUnit* inUnit, long inNewAction);
// the scenario editor's game page (above); announced while a scenario loads too: the editor fills its pages then
void EEModAnnounceEditorGamePageMade(EESEGamePage* inPage, UIForm* inForm, unsigned long& ioIndex,
                                     GE2DPoint& ioPlace);
void EEModAnnounceEditorGamePageLoaded(EESEGamePage* inPage);
void EEModAnnounceEditorGamePageSaved(EESEGamePage* inPage);
void EEModAnnounceEditorGamePageClosed(EESEGamePage* inPage);
// The scenario editor (above). The made and closed ones are called by its constructor and destructor whenever a mod
// listens or declared something for the editor (EEModUIHasEditorDeclarations)
void EEModAnnounceEditorMapMade(EEUIFSEMap* inPanel, EEUIFScenarioEditor* inEditor, unsigned long& ioIndex);
void EEModAnnounceEditorMapClosed(EEUIFSEMap* inPanel, EEUIFScenarioEditor* inEditor);
void EEModAnnounceEditorElevationMade(EEUIFSEElevation* inPanel, EEUIFScenarioEditor* inEditor,
                                      unsigned long& ioIndex);
void EEModAnnounceEditorElevationClosed(EEUIFSEElevation* inPanel, EEUIFScenarioEditor* inEditor);
void EEModAnnounceEditorTerrainMade(EEUIFSETerrain* inPanel, EEUIFScenarioEditor* inEditor, unsigned long& ioIndex);
void EEModAnnounceEditorTerrainClosed(EEUIFSETerrain* inPanel, EEUIFScenarioEditor* inEditor);
void EEModAnnounceEditorUnitsMade(EESEUnit* inPanel, EEUIFScenarioEditor* inEditor, unsigned long& ioIndex);
void EEModAnnounceEditorUnitsClosed(EESEUnit* inPanel, EEUIFScenarioEditor* inEditor);
void EEModAnnounceEditorUnitsUpdate(EESEUnit* inPanel, EEUIFScenarioEditor* inEditor);
void EEModAnnounceEditorMade(EEUIFScenarioEditor* inEditor, unsigned long& ioIndex);
bool EEModAskEditorUnitListed(long inUnitClass, long inPalette, long inOwner, bool inListed);
// whether EEModAskEditorUnitListed is asking its handlers now (EESEUnit::RefillUnitList refuses a refill then)
bool EEModIsAskingEditorUnitListed();
// Create Map clicked (or let go: EEModResumeEditorCreateMap) -> false when a mod holds the map back. The handlers are
// asked in load order from the first, or, when a mod that held it lets it go, from the mod after that one
bool EEModAskEditorCreateMap(EEUIFSEMap* inPanel, long inKind, long inSize);
// The map the mod inMod held back let go: the mods after it are asked, and the map made when none holds it -> false,
// logged, when inMod holds none or the editor is not open
bool EEModResumeEditorCreateMap(const EEMod& inMod);
// the card of the unit bar the unit shares -> the last answer; outHandlerPlace: the place among the handlers of the
// last one that changed the answer it was given (0: none did), so that the bar folds on the pair and two handlers'
// equal answers never meet on one card
long EEModAskSelectionCard(const EEComplexUnit* inUnit, long inUnitClass, long inFamily, long inCategory,
                           unsigned long& outHandlerPlace);
long EEModAskSelectionCardNumber(const EEComplexUnit* inUnit, long inCount, long inNumber);
long EEModAskProductionNumber(const EEComplexUnit* inUnit, long inTechnology, long inQueued, bool inMaking,
                              long inNumber);
bool EEModAskCommandMarker(EEComplexUnit* inUnit, long inCommand, bool inShown);
// the step from inLimit to the next unit limit the set-up screens list (ee/EEGameOptionChoices.h)
long EEModAskUnitLimitStep(long inLimit, long inStep);
// whether the civilization's upgrade inAttribute is bought for the player inPlayer (EECivilization::Buy)
bool EEModAskCanBuyCivAttribute(long inPlayer, long inAttribute, bool inCanBuy);
// The scenario editor (above): whether a ghost may be placed on its tile; whether the brush paints the tile inX, inY
// (the paint tools' EEMap::PaintTerrainRect, and EESEAPaintTerrain::PlantTerrainUnits for the terrain's objects)
bool EEModAskEditorCanPlace(long inUnitClass, long inPlayer, long inX, long inY, bool inCanPlace);
bool EEModAskEditorPaintTile(long inX, long inY, bool inPaint);
void EEModAnnounceEditorRightDrag(float inX, float inY, float inFacing);
void EEModAnnounceEditorAction(EEAction* inAction, bool inDone);
// The camera and the frames (above): whether a left press stops the camera following the unit; the camera's pitch
// (EECameraControl::GetViewPitch), whose last answer is kept while the zoom, the mode and the game's pitch stay those
// it was asked for, until a handler comes or goes; the time the frame before took (EEGraphics::FrameStarting)
bool EEModAskCameraFollowEnds(const EEUnit* inUnit, bool inEnds);
float EEModAskCameraPitch(float inZoom, long inMode, float inPitch);
void EEModAnnounceFrameShown(float inMilliseconds);

// Native input on the UI thread, once per UI pass or decoded startup frame.
// A true result asks the caller to stop the current movie (if any).
using EEModInterfaceInputFunction = bool (*)(bool inMovie);
bool EEModPollInterfaceInput(bool inMovie);
class GERasterizer;
using EEModInterfaceOverlayFunction = void (*)(UIForm*, GERasterizer*, unsigned long);
void EEModDrawInterfaceOverlay(UIForm*, GERasterizer*, unsigned long);
// The game's flow. game_started and game_loaded: exactly one of the two for every game that begins (a saved game:
// game_loaded; a random map, a scenario, a campaign's scenario, the scenario editor's test: game_started), announced
// where the game's load is over: gLoadingSavedGame, which the game sets for a scenario and a campaign too, is false
// again there, so neither tests it, and what the mods saved with a game is with its parts (ee/EEModSaveBlock.h:
// EEModKeepSavedState). Neither is announced for a world the scenario editor opens or loads to edit: no game runs
// there. By the thread that made the game ready (the data pre-loader's, or the interface's for the editor's test),
// before the simulation's next tick, and under the world's write lock, as a tick's events are: inLocked says that
// the caller holds it (as EEWorld::StartGame is told), else it is taken while the handlers run.
void EEModAnnounceGameStarted(bool inLocked);
void EEModAnnounceGameLoaded(bool inLocked);
// before the game's bytes are made, by the thread that saves: the simulation's, between two ticks, for a game's save,
// quick save and autosave (on every player's machine); the interface's for the scenario editor's saves of its
// scenario, which are announced too. No test of gLoadingSavedGame: nothing is saved while a game loads
void EEModAnnounceGameSaving();
// after the world's flush at the tick's end; not while a saved game loads, as player_tick
void EEModAnnounceTickEnd();

// The lobby's CD key a running mod keeps for this player ([Lobby] CDKey in its Mods\<folder>.ini, the stored key's
// bytes as hex digits; the last running mod that has one) -> false when none has. With one, the lobby uses it in
// place of the game's own key: an online service that is not the original's gives its own keys.
bool EEModGetLobbyKey(std::string& outBytes);
// At a sign-in: when no running mod has a key yet, the event lobby_key_needed is announced (a mod of an online
// service asks its server for one and stores it) -> whether a key is there afterwards, in outBytes
bool EEModWantLobbyKey(std::string& outBytes);

#endif
