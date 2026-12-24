// EEModEvents: the table of the events a mod can act on, their handlers and their announcing, and the lobby's key a
// mod keeps (new unit, not in the original game; ee/EEModEvents.h).
#include <windows.h>
#include <string.h>

#include <deque>
#include <set>
#include <string>
#include <typeinfo>
#include <vector>

#include "lle/LowLevelEngine.h"
#include "lle/GE2DPoint.h"
#include "lle/GE3DPoint.h"
#include "lle/GEVector.h"
#include "lle/GEColor.h"
#include "lle/GETextureCoordinate.h"
#include "lle/GE3DPlane.h"
#include "lle/GETerrainMesh.h"
#include "lle/GESurface.h"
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
#include "platform/PlatString.h"

#include "ee/EEPlayer.h"
#include "ee/EEUnit.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EmpireEarth.h"
#include "ee/EEUIManager.h"
#include "ee/EECivilizationManager.h"
#include "ee/EEModCivilizations.h"
#include "ee/EEModCommands.h"
#include "ee/EEModEvents.h"
#include "ee/EEModManager.h"
#include "ee/EEModUI.h"
#include "ee/EEUIFSEMainGroup.h"
#include "ee/EEUIFScenarioEditor.h"
#include "ee/EESEUnit.h"
#include "ee/EEMap.h"
// the scenario editor's actions, which editor_action tells apart (kModEditorActionNames)
#include "ee/EEAction.h"
#include "ee/EETileCoordinate.h"
#include "lle/GETransformation.h"
#include "lle/GERectangle.h"
#include "lle/UString.h"
#include "lle/FSMemoryFile.h"
#include "lle/UIButton.h"
#include "ee/EESEAPlaceUnit.h"
#include "ee/EESEADeleteUnit.h"
#include "ee/EESEAMoveUnit.h"
#include "ee/EESEARotateUnits.h"
#include "ee/EESEAPlaceUnitsAt.h"
#include "ee/EESEAPaintArea.h"
#include "ee/EESEAPaint.h"
#include "ee/EEUIFSEPaint.h"
#include "ee/EEUIFSEPaintElevation.h"
#include "ee/EESEAPaintMoutains.h"
#include "ee/EESEAPaintTerrain.h"
#include "ee/EESEACreateBlankMap.h"
#include "ee/EESEACreateRandomMap.h"
#include "ee/EEUIFSEUndo.h"
#include "ee/EEUIFSERedo.h"
#include "ee/EEAQuickSaveLoad.h"
#include "ee/EESEAQuickSaveLoad.h"
#include "ee/EESEAQuickSaveScenario.h"
#include "ee/EESEASaveScenario.h"
#include "ee/EESEATestScenario.h"
#include "ee/EESEAExitScenario.h"

#include "EEModDatabase.h"

// Every event, in the order they were added, each at its place in kModEventID. A new one also needs its
// `// DEVIATION` mark where the game announces it and its entry in DEVIATIONS.md under "Hooks" (tools/mod_events.py
// refuses the build otherwise).
const EEModEvent kModEvents[kModEventCount] = {
    {"lobby_key_needed", "",
     "The player is signing in to the online lobby and no running mod has a CD key stored for them. A mod of an "
     "online service gets one here and stores it (ee.store.set(\"Lobby\", \"CDKey\", <hex>)): the sign-in then uses it."},
    {"unit_placed", "unit",
     "A unit was placed in a game that is under way, after its player counted it in its town, herd and walls."},
    {"unit_completed", "unit",
     "A unit is complete (a building finished, a unit made), after its player raised its population limit and "
     "counted its wonders and vital buildings, before its town and walls are told."},
    {"unit_removed", "unit",
     "A unit is leaving its player (it dies, is converted or taken off), before its player takes it out of its "
     "counts. Not while the world is cleared at a game's end."},
    {"unit_killed", "unit, killer",
     "A unit was killed (not removed), once for a unit of several parts, after the death statistics and before it "
     "lets go of its cargo, its goals and the unit that hit it last (the killer: nil when there is none)."},
    {"unit_damaged", "unit, attacker, damage",
     "A unit takes damage from a hit (the attacker: nil when nothing attacked), after area effects and morale "
     "changed it and before its hit points are lowered."},
    {"unit_converted", "unit, new_unit",
     "A unit went over to another player: the new unit of that player stands in its place and the old one is "
     "removed."},
    {"unit_action_changed", "unit, action",
     "A unit was given an action (the number of the action it now carries out)."},
    {"research_queued", "unit, technology",
     "A building put a technology or a unit in its queue and its player paid for it."},
    {"research_cancelled", "unit, technology",
     "A technology or a unit was taken out of a building's queue, its cost given back."},
    {"research_completed", "player, technology",
     "A player researched a technology or an epoch."},
    {"epoch_advanced", "player, epoch",
     "A player reached an epoch, after its technologies of earlier epochs became obsolete."},
    {"shot_fired", "unit, target",
     "A unit fired one shot (its hit given, or its projectile launched; a projectile landing fires its own), "
     "before its muzzle effects (the target: nil when it fired at the ground)."},
    {"projectile_hit", "projectile",
     "A projectile came down and gave its hit, before it is dead."},
    {"cargo_loaded", "container, cargo",
     "A unit was taken aboard a transport, a fortress, a carrier or an airport."},
    {"cargo_unloaded", "container, cargo",
     "A unit was let out of its container."},
    {"players_created", "",
     "The players of a new game were made, their units placed and their tech trees set up, before the game "
     "starts."},
    {"civilization_applied", "player",
     "A player's civilization (its name and the upgrades bought for it) was applied to the player: one the player "
     "chose, or the computer player's or the campaign's (not in the scenario editor)."},
    {"player_tick", "player",
     "Every tick of a game, for every player in turn (nature, player 0, first), before the units move."},
    {"damage_dealt", "unit, target, damage -> damage",
     "A question: the damage a unit's hit deals its target, as the game computed it (armour, height, friends) "
     "-> the damage to deal."},
    {"conversion_chance", "priest, target, chance -> chance",
     "A question: the chance, from 0 to 1, that a priest's try this second converts its target -> the chance to "
     "roll against."},
    {"tech_cost", "player, technology, resource, cost -> cost",
     "A question: what a technology or a unit costs a player in one resource (the resource's number) -> the cost. "
     "The interface asks it too, for the buttons' costs, on the watching player's machine alone, so its handlers "
     "are never the simulation's: they never write the saved property store (refused, also when the simulation "
     "asks), nor use what is this machine's alone (ee.store, ee.machine, ee.net)."},
    {"payment", "player, technology, unit_class, scale, paid -> paid",
     "A question: whether the game takes a technology's or a unit's cost (at the scale) from the player now (true) "
     "-> false when the handler dealt with the payment itself (a native module: from other resources, say, which "
     "its can_afford handler let pay), or makes it free. A false also skips the lowering of the technology's "
     "required statistic that the game's payment makes. Asked by the simulation alone (a payment takes the "
     "player's resources): its handlers are the simulation's and write the store."},
    {"unit_opacity", "unit, opacity -> opacity",
     "Presentation, a question: how opaque a unit is drawn this frame for the player watching, from 0 to 1 -> the "
     "opacity to draw it at (below 1 it is drawn see-through, when it is not the game's own answer). Nothing of "
     "the game's may change here."},
    {"command_buttons", "unit",
     "Presentation: the command and research buttons of the player's selected unit were laid out; a native "
     "module may show its own on the group (EEUIFMGMainGroup). Nothing of the game's may change here."},
    {"can_gather", "player, target, resource, gatherable -> gatherable",
     "Presentation, a question: whether the player's selected citizens may gather the target under the pointer "
     "(resource: 2 food, 3 wood, 4 stone, 5 gold, 6 iron) -> false shows the red X and a right-click there only "
     "moves them to it. The player's command alone: units already gathering, and the computer players, are not "
     "asked. Nothing of the game's may change here."},
    {"can_afford", "player, technology, unit_class, scale, count, one_resource, affordable -> affordable",
     "A question: whether a player has the resources for a technology or a unit (count of it, its costs at the "
     "scale) -> true or false. Asked twice for most purchases: for one resource alone paying it (one_resource "
     "true, the scale 1: a technology whose single resource may pay), and for every resource paying its own part "
     "(one_resource false); the payment follows the first answer. What it costs in each resource is tech_cost's; "
     "a handler that lets other resources pay answers payment too, where the game pays: a yes with no payment "
     "handler lets the game take costs the player has not (a resource then goes below zero; an improvement's "
     "payment takes nothing of a short resource but gold and iron). The interface asks it too, for the buttons, "
     "so its handlers are never the simulation's, as tech_cost's."},
    {"can_convert", "priest, target, convertible -> convertible",
     "A question: whether a priest may convert its target now (an enemy's unit, not disabled: resistance, faith, "
     "the priests' and the buildings' rules, a shield) -> true or false. The interface asks it too, for the "
     "pointer, so its handlers are never the simulation's, as tech_cost's."},
    {"unit_action_changing", "unit, action, new_action",
     "A unit is about to take another action (the number of the action it carries out now, 0 for none, and of "
     "the new one), before it takes it: unit_action_changed follows where the action is started by its number."},
    {"editor_game_page_made", "",
     "The scenario editor's game page (a scenario's options) was built; a native module may add a control of its "
     "own below the page's last check box."},
    {"editor_game_page_loaded", "",
     "The scenario editor's game page was set from the scenario; a native module sets its own control."},
    {"editor_game_page_saved", "",
     "The scenario editor's game page was written into the scenario; a native module writes its own control's "
     "option."},
    {"editor_game_page_closed", "",
     "The scenario editor's game page is going; a native module deletes the control it made."},
    {"game_started", "",
     "A game that is not loaded from a save is about to run: a random map, a scenario, a campaign's scenario or "
     "the scenario editor's test. Its world and its players are there (a random map's players_created came before "
     "it) and no tick has run. A saved game's is game_loaded: every game that begins announces one of the two."},
    {"game_loaded", "",
     "A saved game was loaded and is about to go on: its world and its players are there again, and so is what "
     "the mods saved with it (the saved property store's values, a native module's own state). No tick has run "
     "since the load."},
    {"game_saving", "",
     "The game is about to be saved (the Save screen, a quick save, an autosave, the scenario editor's saves of "
     "its scenario), before any of it is written: a mod brings what it keeps in the save up to date here."},
    {"tick_end", "",
     "Every tick of a game, after everything the tick does: the units moved, the scenario's triggers and the "
     "game's end were tested, and the units placed and killed in the tick were put in the world and taken out. "
     "Not once the game is over: a tick does nothing then."},
    {"age_gate", "player, technology, gated -> gated",
     "A question: whether a technology's age keeps it from the player, asked only when nothing else does (its "
     "prerequisites met, it is not hidden nor obsolete) and its age is one the player has not reached: gated is "
     "true, the game's answer -> false makes it available now, to research or build, its age unreached; the player "
     "stays in its age. Asked whenever the game looks (the buttons, a research's start and end, the computer "
     "players), so the answer is never kept: a handler answers from the game's state (ee.properties, "
     "p:researched, p.computer), and the same on every machine. The interface asks it too, so its handlers are "
     "never the simulation's, as tech_cost's."},
    {"editor_map_made", "",
     "The scenario editor's map tab was built, with every other tab. A mod adds its controls here: in a row of the "
     "tab's band above the bottom panel, which grows up by its rows (EEUIFScenarioEditor::AddBandRow and "
     "FlowInBandRow, a script's ee.ui.editor_row and editor_control), or beside one of the tab's controls "
     "(AddBeside, editor_control's beside). The mods' turns follow the load order; a script's declarations "
     "are made in its mod's turn, before the mod's handlers. Rows, places and controls are given only in these "
     "made events."},
    {"editor_map_closed", "",
     "The scenario editor is going and its map tab with it (units first, then terrain, elevation, map; the mods "
     "in reverse load order): a native module deletes the controls it made, which the editor took from the form "
     "and its names just before the mod's turn (a script's are the editor's to delete, after its handlers)."},
    {"editor_elevation_made", "",
     "The scenario editor's elevation tab was built, with every other tab. A mod adds its controls here: in a row of the "
     "tab's band above the bottom panel, which grows up by its rows (EEUIFScenarioEditor::AddBandRow and "
     "FlowInBandRow, a script's ee.ui.editor_row and editor_control), or beside one of the tab's controls "
     "(AddBeside, editor_control's beside). The mods' turns follow the load order; a script's declarations "
     "are made in its mod's turn, before the mod's handlers. Rows, places and controls are given only in these "
     "made events."},
    {"editor_elevation_closed", "",
     "The scenario editor is going and its elevation tab with it (units first, then terrain, elevation, map; the mods "
     "in reverse load order): a native module deletes the controls it made, which the editor took from the form "
     "and its names just before the mod's turn (a script's are the editor's to delete, after its handlers)."},
    {"editor_terrain_made", "",
     "The scenario editor's terrain tab was built, with every other tab. A mod adds its controls here: in a row of the "
     "tab's band above the bottom panel, which grows up by its rows (EEUIFScenarioEditor::AddBandRow and "
     "FlowInBandRow, a script's ee.ui.editor_row and editor_control), or beside one of the tab's controls "
     "(AddBeside, editor_control's beside). The mods' turns follow the load order; a script's declarations "
     "are made in its mod's turn, before the mod's handlers. Rows, places and controls are given only in these "
     "made events."},
    {"editor_terrain_closed", "",
     "The scenario editor is going and its terrain tab with it (units first, then terrain, elevation, map; the mods "
     "in reverse load order): a native module deletes the controls it made, which the editor took from the form "
     "and its names just before the mod's turn (a script's are the editor's to delete, after its handlers)."},
    {"editor_units_made", "",
     "The scenario editor's unit tab was built, with every other tab. A mod adds its controls here: in a row of the "
     "tab's band above the bottom panel, which grows up by its rows (EEUIFScenarioEditor::AddBandRow and "
     "FlowInBandRow, a script's ee.ui.editor_row and editor_control), or beside one of the tab's controls "
     "(AddBeside, editor_control's beside). The mods' turns follow the load order; a script's declarations "
     "are made in its mod's turn, before the mod's handlers. Rows, places and controls are given only in these "
     "made events."},
    {"editor_units_closed", "",
     "The scenario editor is going and its unit tab with it (units first, then terrain, elevation, map; the mods "
     "in reverse load order): a native module deletes the controls it made, which the editor took from the form "
     "and its names just before the mod's turn (a script's are the editor's to delete, after its handlers)."},
    {"editor_units_update", "placing",
     "Every frame the unit tab of the scenario editor is shown, after the tab laid its pane out: placing is whether "
     "a unit type, a wall or a gate is being placed. A mod shows or hides what belongs to placing here. Nothing of "
     "the scenario may change here."},
    {"editor_made", "",
     "The scenario editor was built, every tab and every mod's tab controls made. A mod binds its keys "
     "(EEUIFScenarioEditor::AddModHotKey, a script's ee.ui.editor_key) and puts its events on editor controls "
     "(AddTriggerEvent, a script's ee.ui.on on an editor name) here and only here, so that they run in load order."},
    {"editor_unit_listed", "unit_class, palette, owner, listed -> listed",
     "A question: whether the scenario editor's unit list shows a unit class as it fills the list (palette: the "
     "palette chosen, 0 land, 1 air, 2 naval, 3 structures, 4 heroes, 5 resources; owner: 0 World, 1 Players), "
     "listed the answer so far -> true or false. Asked for every class the scenario may hold that the owner may "
     "place, so a mod hides one or shows one of another palette. ee.ui.refill(\"units.unit_list\") fills the list "
     "again (as the game's refresh, it selects the first line, which starts placing it)."},
    {"editor_create_map", "kind, size, create -> create",
     "A question, when Create Map is clicked in the scenario editor (kind: 0 blank, 1 random, 2 random with the "
     "typed seed; size: the size list's line, 0 .. 5 the game's, past them the mods' map sizes) -> false holds "
     "the map back: a mod asks the player something first (its form: ee.ui.open) and then lets it go on with "
     "ee.ui.create_map() (a native module: EEModResumeEditorCreateMap), which asks the mods after it and makes "
     "the map when none holds it."},
    {"selection_card", "unit, unit_class, family, category, card -> card",
     "Presentation, a question, as a unit enters the watched player's selection: which card of the unit bar it "
     "shares (card: the answer so far, -1) -> a number 0 or more puts it on the card of the units that gave the "
     "same number (the same handler's), below 0 a card of its own. Asked once while the unit stays selected, so the "
     "answer may not depend on what changes (its health). A card shows its first unit's picture and its units' "
     "average health; a click on it selects its units, a right click drops them. Nothing of the game's may change "
     "here."},
    {"selection_card_number", "unit, count, number -> number",
     "Presentation, a question, for each card of the unit bar once the mods' cards hold units together: the number "
     "shown on the card (unit: its first unit; count: its units; number: the answer so far, count when 2 or more, "
     "else -1) -> the number, below 0 none. Nothing of the game's may change here."},
    {"production_number", "unit, technology, queued, making, number -> number",
     "Presentation, a question, for each production button of the watched player's unit in the panel, as the game "
     "counts its queue: the number shown on the button (queued: the technology's entries in the unit's queue, the "
     "one being made not among them; making: whether the unit makes the technology now; number: the answer so far, "
     "queued when above 0, else -1) -> the number, below 0 none (0 shows \"0\"). Nothing of the game's may change "
     "here."},
    {"command_marker", "unit, command, shown -> shown",
     "A question, as a group order's markers are made on the goals its units queued: whether the unit's goal shows "
     "a marker (command: 0 move, 1 attack, 2 target, 3 unload; shown: the answer so far, the game's: the units of "
     "the first 15 slots of a group in no formation, of the first 20 in the five ranked formations, about 20 spread "
     "through the group in the other two) -> true or false. The markers are effects every machine makes, the "
     "watching player's alone drawing them, so the answer is the simulation's: the same on every machine (a "
     "setting of the Mods page, not this machine's). An unload shows 10 markers at most."},
    {"unit_limit_step", "limit, step -> step",
     "A question, as the game's set-up screens list the unit limits from world value #26's least to its most: the "
     "step from a limit to the next one listed (step: the answer so far, the game's 50) -> the step, 1 or more (a "
     "smaller answer is refused, logged). Asked many times for each list, outside the simulation. The players of a "
     "game list the same limits only when the answer comes from the mods' data or the Mods page's settings alike."},
    {"can_buy_civ_attribute", "player, civ_attribute, can_buy -> can_buy",
     "A question, as a civilization's upgrade is bought for a player in a game: a new game's civilization (the "
     "player's, a computer player's, a campaign's kept one), and in Art of Conquest's game an upgrade granted by "
     "adaptation as a town is taken (civ_attribute: the upgrade's category, its number among the civ_attribute "
     "table's rows with an index above 0; can_buy: the answer so far, true) -> false passes it over: not paid, recorded or applied, and the "
     "civilization's other upgrades are bought still. A refused adaptation grants nothing, though its message says "
     "it was acquired, and it picks a refused power again at the next town (the first the other player has): "
     "refuse by category. A saved game applies again only what was bought; the scenario editor is not asked. "
     "ee.game.kind tells a random map from a scenario or a campaign."},
    {"editor_can_place", "unit_class, player, x, y, can_place -> can_place",
     "A question, each time the scenario editor moves its placing ghosts under the pointer: whether a ghost of the "
     "unit class may be placed for the player on the tile x, y it would stand on (can_place: the answer so far, the "
     "game's) -> true or false; a click places only where the answer is true. An airport's runways follow the "
     "answer for the airport, and a runway refused refuses the airport. A tile off the map is refused after the "
     "handlers. Not asked in a game, nor in the editor's test of its scenario."},
    {"editor_paint_tile", "x, y, height, slope, cliff, paint -> paint",
     "A question, for each tile the scenario editor's terrain brush paints, and again for each object of the "
     "terrain the brush plants on a tile (a forest's trees): whether it paints the tile, or plants there (height: the "
     "ground's at the tile's middle; slope: its highest corner less its lowest; cliff: whether its terrain type is a "
     "cliff's; paint: the answer so far, true) -> false leaves the tile as it is. The brush's terrain is the terrain "
     "tab's selection (ee.ui.value(\"terrain.type_list\"))."},
    {"editor_right_drag", "x, y, facing",
     "The scenario editor's right drag turned the selected units to a facing: x, y the press point on the map, "
     "facing the yaw they were turned to. A mod lays them out in its own way here (ee.ui.editor_selection, "
     "ee.ui.editor_unit, ee.ui.editor_place). Each move of the pointer past the drag's threshold announces it."},
    {"editor_action", "kind, done",
     "Each action the scenario editor runs (a unit placed, moved, turned or deleted, a stroke of a paint tool, a map "
     "made, undo and redo, the saves, the test and the exit), before it runs (done false: the mods in load order) "
     "and after (done true: in reverse load order). kind: its number, its name by ee.editor_actions "
     "(ee.editor_actions.paint_terrain; other for an action none of them names). A mod keeps what an undo of its "
     "own needs here; an action a handler posts (ee.ui.editor_place) runs after this one."},
    {"camera_follow_ends", "unit, ends -> ends",
     "Presentation, a question, as a left press of the game's view (its normal mouse mode, or its camera mode) "
     "would stop the camera following a unit (unit: the unit it follows; ends: the answer so far, true) -> false "
     "keeps the camera following it. The camera's own moves (a scroll by the screen's edges or the arrow keys, a "
     "jump to a place) still end a follow. Nothing of the game's may change here."},
    {"camera_pitch", "zoom, mode, pitch -> pitch",
     "Presentation, a question: the angle the camera looks down at, in radians (below 0: down), for its zoom (0 "
     "near to 1 far; the free camera's -1 to 1) in its mode (0 normal, 1 epic, 2 world: the player's isometric "
     "view outside the free camera and the cinematics, 3 free; pitch: the answer so far, the game's) -> the pitch. "
     "Asked on the drawing's thread only when the zoom, the mode or the game's pitch changed or a handler came or "
     "went, the answer kept until then, so it may depend on nothing else. The mini map's outline of the view takes "
     "the camera's answer. Nothing of the game's may change here."},
    {"frame_shown", "milliseconds",
     "Presentation: a frame is about to be drawn, and the one before was shown (milliseconds: the time the frame "
     "before took, as the clock measured it). On the drawing's thread, at every frame (not while a saved game "
     "loads): a handler keeps to sums and an occasional ee.log (a frame log, ee.sound.statistics)."},
     {"interface_input", "movie -> skip",
     "Native presentation input, on the UI thread. Return true to skip the current movie."},
    {"interface_overlay", "form, rasterizer, screen",
     "Native presentation drawing after the copied forms, under the draw lock."},
};

EEModHandler* gModHandlers[kModEventCount];

// How many handlers that are not the simulation's run on this thread (a question asked inside another's handler
// counts again): EEModIsOutsideSimulation. One count for each thread: the drawing's and the interface's ask theirs
// while the physics thread runs the simulation's
static thread_local unsigned long tOutsideSimulation;

bool EEModIsOutsideSimulation()
{
    return tOutsideSimulation != 0;
}

EEModOutsideSimulation::EEModOutsideSimulation()
{
    tOutsideSimulation++;
}

EEModOutsideSimulation::~EEModOutsideSimulation()
{
    tOutsideSimulation--;
}

bool EEModIsInScenarioEditor()
{
    return gUIManager != NULL && gUIManager->GetInScenarioEditor();
}

bool EEModIsAskedBySimulationToo(const char* inName)
{
    return strcmp(inName, kModEvents[kModEventTechCost].mName) == 0 ||
           strcmp(inName, kModEvents[kModEventCanAfford].mName) == 0 ||
           strcmp(inName, kModEvents[kModEventCanConvert].mName) == 0 ||
           strcmp(inName, kModEvents[kModEventAgeGate].mName) == 0;
}

bool EEModIsEditorEvent(const char* inName)
{
    for (unsigned long i = kModEventEditorMapMade; i <= kModEventEditorCreateMap; i++)
        if (strcmp(inName, kModEvents[i].mName) == 0)
            return true;
    for (unsigned long i = kModEventEditorCanPlace; i <= kModEventEditorAction; i++)
        if (strcmp(inName, kModEvents[i].mName) == 0)
            return true;
    return false;
}

const EEModEvent* EEModFindEvent(const char* inName)
{
    for (unsigned long i = 0; i < kModEventCount; i++) {
        if (strcmp(kModEvents[i].mName, inName) == 0)
            return &kModEvents[i];
    }
    return NULL;
}

unsigned long EEModLoadPlace(const std::string& inModID)
{
    unsigned long i;
    for (i = 0; i < gModManager.GetActiveCount(); i++) {
        if (PlatStrICmp(gModManager.GetActive(i).mID.c_str(), inModID.c_str()) == 0)
            break;
    }
    return i;
}

// camera_pitch's last question and its answer (EEModAskCameraPitch): the camera reads its pitch at every frame, and the
// handlers are asked again only when the zoom, the mode or the game's pitch changed, or a handler came or went (two
// threads asking at once cost one ask more)
struct EEModCameraPitchAsked {
    bool mAsked;
    float mZoom;
    long mMode;
    float mPitch;
    float mAnswer;
};
static EEModCameraPitchAsked sCameraPitchAsked;

bool EEModAddHandler(const EEMod& inMod, const char* inName, EEModFunction inFunction, void* inState, int inReference)
{
    const EEModEvent* theEvent = EEModFindEvent(inName);
    if (theEvent == NULL || (inFunction == NULL &&
        (theEvent == &kModEvents[kModEventInterfaceInput] || theEvent == &kModEvents[kModEventInterfaceOverlay])))
        return false;
    EEModHandler* theHandler = new EEModHandler;
    theHandler->mModID = inMod.mID;
    theHandler->mFunction = inFunction;
    theHandler->mState = inState;
    theHandler->mReference = inReference;
    // (after every handler of a mod before it or of its own: the load order, then the order the mod asked in)
    unsigned long thePlace = EEModLoadPlace(inMod.mID);
    EEModHandler** theLink = &gModHandlers[theEvent - kModEvents];
    while (*theLink != NULL && EEModLoadPlace((*theLink)->mModID) <= thePlace)
        theLink = &(*theLink)->mNext;
    theHandler->mNext = *theLink;
    *theLink = theHandler;
    sCameraPitchAsked.mAsked = false;
    return true;
}

// Every handler inModID names (every one when it is NULL) dropped, a script's only when inScriptsOnly
static void EEModDrop(const std::string* inModID, bool inScriptsOnly)
{
    for (unsigned long i = 0; i < kModEventCount; i++) {
        EEModHandler** theLink = &gModHandlers[i];
        while (*theLink != NULL) {
            EEModHandler* theHandler = *theLink;
            if ((inModID != NULL && PlatStrICmp(theHandler->mModID.c_str(), inModID->c_str()) != 0) ||
                (inScriptsOnly && theHandler->mFunction != NULL)) {
                theLink = &theHandler->mNext;
                continue;
            }
            *theLink = theHandler->mNext;
            delete theHandler;
        }
    }
    sCameraPitchAsked.mAsked = false;
}

void EEModDropHandlers(const std::string& inModID)
{
    EEModDrop(&inModID, false);
}

void EEModDropScriptHandlers()
{
    EEModDrop(NULL, true);
}

unsigned long EEModFireEvent(const char* inName)
{
    const EEModEvent* theEvent = EEModFindEvent(inName);
    if (theEvent == NULL || theEvent->mArguments[0] != 0)
        return 0;
    unsigned long theCount = 0;
    EEModScriptCall theCall;
    for (EEModHandler* theHandler = gModHandlers[theEvent - kModEvents]; theHandler != NULL;
         theHandler = theHandler->mNext) {
        if (theHandler->mFunction != NULL)
            ((EEModLobbyKeyNeededFunction)theHandler->mFunction)();
        else
            EEModCallScript(*theHandler, inName, theCall);
        theCount++;
    }
    return theCount;
}

// ---- the announcing: a script's handler is given numbers (ee/EEModEvents.h)

static void EEModGive(EEModScriptCall& ioCall, long inValue)
{
    ioCall.mIsNil[ioCall.mCount] = false;
    ioCall.mKinds[ioCall.mCount] = EEModScriptCall::kWhole;
    ioCall.mArguments[ioCall.mCount++] = (double)inValue;
}

static void EEModGiveNumber(EEModScriptCall& ioCall, double inValue)
{
    ioCall.mIsNil[ioCall.mCount] = false;
    ioCall.mKinds[ioCall.mCount] = EEModScriptCall::kNumber;
    ioCall.mArguments[ioCall.mCount++] = inValue;
}

static void EEModGiveYesNo(EEModScriptCall& ioCall, bool inValue)
{
    ioCall.mIsNil[ioCall.mCount] = false;
    ioCall.mKinds[ioCall.mCount] = EEModScriptCall::kYesNo;
    ioCall.mArguments[ioCall.mCount++] = inValue ? 1.0 : 0.0;
}

static void EEModGiveUnit(EEModScriptCall& ioCall, const EEUnit* inUnit)
{
    ioCall.mIsNil[ioCall.mCount] = inUnit == NULL;
    ioCall.mKinds[ioCall.mCount] = EEModScriptCall::kWhole;
    ioCall.mArguments[ioCall.mCount++] = inUnit != NULL ? (double)(long)inUnit->mUnitID : 0.0;
}

static void EEModGivePlayer(EEModScriptCall& ioCall, const EEPlayer* inPlayer)
{
    ioCall.mIsNil[ioCall.mCount] = inPlayer == NULL;
    ioCall.mKinds[ioCall.mCount] = EEModScriptCall::kWhole;
    ioCall.mArguments[ioCall.mCount++] = inPlayer != NULL ? (double)(long)inPlayer->mPlayerID : 0.0;
}

void EEModAnnounceUnitPlaced(EEUnit* inUnit)
{
    if (gLoadingSavedGame)
        return;
    EEModScriptCall theCall;
    EEModGiveUnit(theCall, inUnit);
    for (EEModHandler* theHandler = gModHandlers[kModEventUnitPlaced]; theHandler != NULL;
         theHandler = theHandler->mNext) {
        if (theHandler->mFunction != NULL)
            ((EEModUnitPlacedFunction)theHandler->mFunction)(inUnit);
        else
            EEModCallScript(*theHandler, "unit_placed", theCall);
    }
}

void EEModAnnounceUnitCompleted(EEComplexUnit* inUnit)
{
    if (gLoadingSavedGame)
        return;
    EEModScriptCall theCall;
    EEModGiveUnit(theCall, inUnit);
    for (EEModHandler* theHandler = gModHandlers[kModEventUnitCompleted]; theHandler != NULL;
         theHandler = theHandler->mNext) {
        if (theHandler->mFunction != NULL)
            ((EEModUnitCompletedFunction)theHandler->mFunction)(inUnit);
        else
            EEModCallScript(*theHandler, "unit_completed", theCall);
    }
}

void EEModAnnounceUnitRemoved(EEUnit* inUnit)
{
    // (nor while the world is cleared at a game's end: UnitTaken runs then for every unit)
    if (gLoadingSavedGame || gWorldClearing)
        return;
    EEModScriptCall theCall;
    EEModGiveUnit(theCall, inUnit);
    for (EEModHandler* theHandler = gModHandlers[kModEventUnitRemoved]; theHandler != NULL;
         theHandler = theHandler->mNext) {
        if (theHandler->mFunction != NULL)
            ((EEModUnitRemovedFunction)theHandler->mFunction)(inUnit);
        else
            EEModCallScript(*theHandler, "unit_removed", theCall);
    }
}

void EEModAnnounceUnitKilled(EEComplexUnit* inUnit, EEComplexUnit* inKiller)
{
    if (gLoadingSavedGame)
        return;
    EEModScriptCall theCall;
    EEModGiveUnit(theCall, inUnit);
    EEModGiveUnit(theCall, inKiller);
    for (EEModHandler* theHandler = gModHandlers[kModEventUnitKilled]; theHandler != NULL;
         theHandler = theHandler->mNext) {
        if (theHandler->mFunction != NULL)
            ((EEModUnitKilledFunction)theHandler->mFunction)(inUnit, inKiller);
        else
            EEModCallScript(*theHandler, "unit_killed", theCall);
    }
}

void EEModAnnounceUnitDamaged(EEUnit* inUnit, EEUnit* inAttacker, long inDamage)
{
    if (gLoadingSavedGame)
        return;
    EEModScriptCall theCall;
    EEModGiveUnit(theCall, inUnit);
    EEModGiveUnit(theCall, inAttacker);
    EEModGive(theCall, inDamage);
    for (EEModHandler* theHandler = gModHandlers[kModEventUnitDamaged]; theHandler != NULL;
         theHandler = theHandler->mNext) {
        if (theHandler->mFunction != NULL)
            ((EEModUnitDamagedFunction)theHandler->mFunction)(inUnit, inAttacker, inDamage);
        else
            EEModCallScript(*theHandler, "unit_damaged", theCall);
    }
}

void EEModAnnounceUnitConverted(EEComplexUnit* inUnit, EEComplexUnit* inNewUnit)
{
    if (gLoadingSavedGame)
        return;
    EEModScriptCall theCall;
    EEModGiveUnit(theCall, inUnit);
    EEModGiveUnit(theCall, inNewUnit);
    for (EEModHandler* theHandler = gModHandlers[kModEventUnitConverted]; theHandler != NULL;
         theHandler = theHandler->mNext) {
        if (theHandler->mFunction != NULL)
            ((EEModUnitConvertedFunction)theHandler->mFunction)(inUnit, inNewUnit);
        else
            EEModCallScript(*theHandler, "unit_converted", theCall);
    }
}

void EEModAnnounceUnitActionChanged(EEComplexUnit* inUnit, long inAction)
{
    if (gLoadingSavedGame)
        return;
    EEModScriptCall theCall;
    EEModGiveUnit(theCall, inUnit);
    EEModGive(theCall, inAction);
    for (EEModHandler* theHandler = gModHandlers[kModEventUnitActionChanged]; theHandler != NULL;
         theHandler = theHandler->mNext) {
        if (theHandler->mFunction != NULL)
            ((EEModUnitActionChangedFunction)theHandler->mFunction)(inUnit, inAction);
        else
            EEModCallScript(*theHandler, "unit_action_changed", theCall);
    }
}

void EEModAnnounceResearchQueued(EEComplexUnit* inUnit, long inTechnology)
{
    if (gLoadingSavedGame)
        return;
    EEModScriptCall theCall;
    EEModGiveUnit(theCall, inUnit);
    EEModGive(theCall, inTechnology);
    for (EEModHandler* theHandler = gModHandlers[kModEventResearchQueued]; theHandler != NULL;
         theHandler = theHandler->mNext) {
        if (theHandler->mFunction != NULL)
            ((EEModResearchQueuedFunction)theHandler->mFunction)(inUnit, inTechnology);
        else
            EEModCallScript(*theHandler, "research_queued", theCall);
    }
}

void EEModAnnounceResearchCancelled(EEComplexUnit* inUnit, long inTechnology)
{
    if (gLoadingSavedGame)
        return;
    EEModScriptCall theCall;
    EEModGiveUnit(theCall, inUnit);
    EEModGive(theCall, inTechnology);
    for (EEModHandler* theHandler = gModHandlers[kModEventResearchCancelled]; theHandler != NULL;
         theHandler = theHandler->mNext) {
        if (theHandler->mFunction != NULL)
            ((EEModResearchCancelledFunction)theHandler->mFunction)(inUnit, inTechnology);
        else
            EEModCallScript(*theHandler, "research_cancelled", theCall);
    }
}

void EEModAnnounceResearchCompleted(EEPlayer* inPlayer, long inTechnology)
{
    if (gLoadingSavedGame)
        return;
    EEModScriptCall theCall;
    EEModGivePlayer(theCall, inPlayer);
    EEModGive(theCall, inTechnology);
    for (EEModHandler* theHandler = gModHandlers[kModEventResearchCompleted]; theHandler != NULL;
         theHandler = theHandler->mNext) {
        if (theHandler->mFunction != NULL)
            ((EEModResearchCompletedFunction)theHandler->mFunction)(inPlayer, inTechnology);
        else
            EEModCallScript(*theHandler, "research_completed", theCall);
    }
}

void EEModAnnounceEpochAdvanced(EEPlayer* inPlayer, long inEpoch)
{
    if (gLoadingSavedGame)
        return;
    EEModScriptCall theCall;
    EEModGivePlayer(theCall, inPlayer);
    EEModGive(theCall, inEpoch);
    for (EEModHandler* theHandler = gModHandlers[kModEventEpochAdvanced]; theHandler != NULL;
         theHandler = theHandler->mNext) {
        if (theHandler->mFunction != NULL)
            ((EEModEpochAdvancedFunction)theHandler->mFunction)(inPlayer, inEpoch);
        else
            EEModCallScript(*theHandler, "epoch_advanced", theCall);
    }
}

void EEModAnnounceShotFired(EEComplexUnit* inUnit, EEUnit* inTarget)
{
    if (gLoadingSavedGame)
        return;
    EEModScriptCall theCall;
    EEModGiveUnit(theCall, inUnit);
    EEModGiveUnit(theCall, inTarget);
    for (EEModHandler* theHandler = gModHandlers[kModEventShotFired]; theHandler != NULL;
         theHandler = theHandler->mNext) {
        if (theHandler->mFunction != NULL)
            ((EEModShotFiredFunction)theHandler->mFunction)(inUnit, inTarget);
        else
            EEModCallScript(*theHandler, "shot_fired", theCall);
    }
}

void EEModAnnounceProjectileHit(EEComplexUnit* inProjectile)
{
    if (gLoadingSavedGame)
        return;
    EEModScriptCall theCall;
    EEModGiveUnit(theCall, inProjectile);
    for (EEModHandler* theHandler = gModHandlers[kModEventProjectileHit]; theHandler != NULL;
         theHandler = theHandler->mNext) {
        if (theHandler->mFunction != NULL)
            ((EEModProjectileHitFunction)theHandler->mFunction)(inProjectile);
        else
            EEModCallScript(*theHandler, "projectile_hit", theCall);
    }
}

void EEModAnnounceCargoLoaded(EEComplexUnit* inContainer, EEComplexUnit* inCargo)
{
    if (gLoadingSavedGame)
        return;
    EEModScriptCall theCall;
    EEModGiveUnit(theCall, inContainer);
    EEModGiveUnit(theCall, inCargo);
    for (EEModHandler* theHandler = gModHandlers[kModEventCargoLoaded]; theHandler != NULL;
         theHandler = theHandler->mNext) {
        if (theHandler->mFunction != NULL)
            ((EEModCargoLoadedFunction)theHandler->mFunction)(inContainer, inCargo);
        else
            EEModCallScript(*theHandler, "cargo_loaded", theCall);
    }
}

void EEModAnnounceCargoUnloaded(EEComplexUnit* inContainer, EEComplexUnit* inCargo)
{
    if (gLoadingSavedGame)
        return;
    EEModScriptCall theCall;
    EEModGiveUnit(theCall, inContainer);
    EEModGiveUnit(theCall, inCargo);
    for (EEModHandler* theHandler = gModHandlers[kModEventCargoUnloaded]; theHandler != NULL;
         theHandler = theHandler->mNext) {
        if (theHandler->mFunction != NULL)
            ((EEModCargoUnloadedFunction)theHandler->mFunction)(inContainer, inCargo);
        else
            EEModCallScript(*theHandler, "cargo_unloaded", theCall);
    }
}

void EEModAnnouncePlayersCreated()
{
    if (gLoadingSavedGame)
        return;
    EEModFireEvent("players_created");
}

bool EEModHearsCivilizationApplied()
{
    return gModHandlers[kModEventCivilizationApplied] != NULL || EEModUsesCivilizationTags();
}

void EEModAnnounceCivilizationApplied(EEPlayer* inPlayer)
{
    // (nor while the scenario editor sets a player's civilization: no game runs, and its players are the scenario's)
    if (gLoadingSavedGame || EEModIsInScenarioEditor())
        return;
    EEModApplyCivilizationTraits(inPlayer);
    EEModScriptCall theCall;
    EEModGivePlayer(theCall, inPlayer);
    for (EEModHandler* theHandler = gModHandlers[kModEventCivilizationApplied]; theHandler != NULL;
         theHandler = theHandler->mNext) {
        if (theHandler->mFunction != NULL)
            ((EEModCivilizationAppliedFunction)theHandler->mFunction)(inPlayer);
        else
            EEModCallScript(*theHandler, "civilization_applied", theCall);
    }
}

void EEModAnnouncePlayerTick()
{
    if (gLoadingSavedGame)
        return;
    for (unsigned long i = 0; i < gWorld.mNumPlayers; i++) {
        EEPlayer* thePlayer = gWorld.mPlayers[i];
        if (thePlayer == NULL)
            continue;
        EEModScriptCall theCall;
        EEModGivePlayer(theCall, thePlayer);
        for (EEModHandler* theHandler = gModHandlers[kModEventPlayerTick]; theHandler != NULL;
             theHandler = theHandler->mNext) {
            if (theHandler->mFunction != NULL)
                ((EEModPlayerTickFunction)theHandler->mFunction)(thePlayer);
            else
                EEModCallScript(*theHandler, "player_tick", theCall);
        }
    }
}

long EEModAskDamageDealt(EEComplexUnit* inUnit, EEUnit* inTarget, long inDamage)
{
    EEModScriptCall theCall;
    EEModGiveUnit(theCall, inUnit);
    EEModGiveUnit(theCall, inTarget);
    theCall.mAnswerKind = EEModScriptCall::kWhole;
    long theDamage = inDamage;
    for (EEModHandler* theHandler = gModHandlers[kModEventDamageDealt]; theHandler != NULL;
         theHandler = theHandler->mNext) {
        if (theHandler->mFunction != NULL) {
            theDamage = ((EEModDamageDealtFunction)theHandler->mFunction)(inUnit, inTarget, theDamage);
        } else {
            theCall.mAnswer = (double)theDamage;
            EEModCallScript(*theHandler, "damage_dealt", theCall);
            theDamage = (long)theCall.mAnswer;
        }
    }
    return theDamage;
}

double EEModAskConversionChance(EEComplexUnit* inPriest, EEComplexUnit* inTarget, double inChance)
{
    EEModScriptCall theCall;
    EEModGiveUnit(theCall, inPriest);
    EEModGiveUnit(theCall, inTarget);
    theCall.mAnswerKind = EEModScriptCall::kNumber;
    double theChance = inChance;
    for (EEModHandler* theHandler = gModHandlers[kModEventConversionChance]; theHandler != NULL;
         theHandler = theHandler->mNext) {
        if (theHandler->mFunction != NULL) {
            theChance = ((EEModConversionChanceFunction)theHandler->mFunction)(inPriest, inTarget, theChance);
        } else {
            theCall.mAnswer = theChance;
            EEModCallScript(*theHandler, "conversion_chance", theCall);
            theChance = theCall.mAnswer;
        }
    }
    return theChance;
}

long EEModAskTechCost(EETechTreeNode* inTechnology, long inResource, long inUnitClass, long inCost)
{
    EEModScriptCall theCall;
    EEModGivePlayer(theCall, inTechnology->mTree->GetPlayer());
    EEModGive(theCall, inTechnology->mData->mID);
    EEModGive(theCall, inResource);
    theCall.mAnswerKind = EEModScriptCall::kWhole;
    long theCost = inCost;
    // (the interface asks it too, for the buttons' costs: its handlers are not the simulation's, also when the
    // simulation asks, so that a handler is the same whoever asks: kModEvents' line)
    EEModOutsideSimulation theOutside;
    for (EEModHandler* theHandler = gModHandlers[kModEventTechCost]; theHandler != NULL;
         theHandler = theHandler->mNext) {
        if (theHandler->mFunction != NULL) {
            theCost = ((EEModTechCostFunction)theHandler->mFunction)(inTechnology, inResource, inUnitClass, theCost);
        } else {
            theCall.mAnswer = (double)theCost;
            EEModCallScript(*theHandler, "tech_cost", theCall);
            theCost = (long)theCall.mAnswer;
        }
    }
    return theCost;
}

bool EEModAskPayment(EEPlayer* inPlayer, EETechTreeNode* inTechnology, long inUnitType, float inFraction)
{
    EEModScriptCall theCall;
    EEModGivePlayer(theCall, inPlayer);
    EEModGive(theCall, inTechnology->mData->mID);
    EEModGive(theCall, inUnitType);
    EEModGiveNumber(theCall, inFraction);
    theCall.mAnswerKind = EEModScriptCall::kYesNo;
    bool theIsPaid = true;
    // (asked only where a payment is made, EEPlayer::Pay, which the simulation alone calls: its handlers are the
    // simulation's)
    for (EEModHandler* theHandler = gModHandlers[kModEventPayment]; theHandler != NULL;
         theHandler = theHandler->mNext) {
        if (theHandler->mFunction != NULL) {
            theIsPaid = ((EEModPaymentFunction)theHandler->mFunction)(inPlayer, inTechnology, inUnitType, inFraction,
                                                                     theIsPaid);
        } else {
            theCall.mAnswer = theIsPaid ? 1.0 : 0.0;
            EEModCallScript(*theHandler, "payment", theCall);
            theIsPaid = theCall.mAnswer != 0.0;
        }
    }
    return theIsPaid;
}

bool EEModAskAgeGate(EETechTreeNode* inTechnology)
{
    EEModScriptCall theCall;
    EEModGivePlayer(theCall, inTechnology->mTree->GetPlayer());
    EEModGive(theCall, inTechnology->mData->mID);
    theCall.mAnswerKind = EEModScriptCall::kYesNo;
    bool theIsGated = true;
    // (the interface asks it too, for the buttons: its handlers are not the simulation's, as tech_cost's)
    EEModOutsideSimulation theOutside;
    for (EEModHandler* theHandler = gModHandlers[kModEventAgeGate]; theHandler != NULL;
         theHandler = theHandler->mNext) {
        if (theHandler->mFunction != NULL) {
            theIsGated = ((EEModAgeGateFunction)theHandler->mFunction)(inTechnology, theIsGated);
        } else {
            theCall.mAnswer = theIsGated ? 1.0 : 0.0;
            EEModCallScript(*theHandler, "age_gate", theCall);
            theIsGated = theCall.mAnswer != 0.0;
        }
    }
    return theIsGated;
}

float EEModAskUnitOpacity(const EEUnit* inUnit, float inOpacity)
{
    EEModScriptCall theCall;
    EEModGiveUnit(theCall, inUnit);
    theCall.mAnswerKind = EEModScriptCall::kNumber;
    float theOpacity = inOpacity;
    EEModOutsideSimulation theOutside;
    for (EEModHandler* theHandler = gModHandlers[kModEventUnitOpacity]; theHandler != NULL;
         theHandler = theHandler->mNext) {
        if (theHandler->mFunction != NULL) {
            theOpacity = ((EEModUnitOpacityFunction)theHandler->mFunction)(inUnit, theOpacity);
        } else {
            theCall.mAnswer = theOpacity;
            EEModCallScript(*theHandler, "unit_opacity", theCall);
            theOpacity = (float)theCall.mAnswer;
        }
    }
    return theOpacity;
}

void EEModAnnounceCommandButtons(EEUIFMGMainGroup* inGroup, const EEUnit* inUnit)
{
    if (gLoadingSavedGame)
        return;
    EEModScriptCall theCall;
    EEModGiveUnit(theCall, inUnit);
    EEModOutsideSimulation theOutside;
    for (EEModHandler* theHandler = gModHandlers[kModEventCommandButtons]; theHandler != NULL;
         theHandler = theHandler->mNext) {
        if (theHandler->mFunction != NULL)
            ((EEModCommandButtonsFunction)theHandler->mFunction)(inGroup, inUnit);
        else
            EEModCallScript(*theHandler, "command_buttons", theCall);
    }
}

bool EEModAskCanGather(const EEPlayer* inPlayer, const EEUnit* inTarget, bool inCanGather)
{
    EEModScriptCall theCall;
    EEModGivePlayer(theCall, inPlayer);
    EEModGiveUnit(theCall, inTarget);
    EEModGive(theCall, (long)inTarget->GetResourceType());
    theCall.mAnswerKind = EEModScriptCall::kYesNo;
    bool theCanGather = inCanGather;
    EEModOutsideSimulation theOutside;
    for (EEModHandler* theHandler = gModHandlers[kModEventCanGather]; theHandler != NULL;
         theHandler = theHandler->mNext) {
        if (theHandler->mFunction != NULL) {
            theCanGather = ((EEModCanGatherFunction)theHandler->mFunction)(inPlayer, inTarget, theCanGather);
        } else {
            theCall.mAnswer = theCanGather ? 1.0 : 0.0;
            EEModCallScript(*theHandler, "can_gather", theCall);
            theCanGather = theCall.mAnswer != 0.0;
        }
    }
    return theCanGather;
}

bool EEModAskCanAfford(EEPlayer* inPlayer, EETechTreeNode* inTechnology, long inUnitClass, float inScale, long inCount,
                       bool inOneResource, bool inCanAfford)
{
    EEModScriptCall theCall;
    EEModGivePlayer(theCall, inPlayer);
    EEModGive(theCall, inTechnology->mData->mID);
    EEModGive(theCall, inUnitClass);
    EEModGiveNumber(theCall, inScale);
    EEModGive(theCall, inCount);
    EEModGiveYesNo(theCall, inOneResource);
    theCall.mAnswerKind = EEModScriptCall::kYesNo;
    bool theCanAfford = inCanAfford;
    // (the interface asks it too, for the buttons: its handlers are not the simulation's, as tech_cost's)
    EEModOutsideSimulation theOutside;
    for (EEModHandler* theHandler = gModHandlers[kModEventCanAfford]; theHandler != NULL;
         theHandler = theHandler->mNext) {
        if (theHandler->mFunction != NULL) {
            theCanAfford = ((EEModCanAffordFunction)theHandler->mFunction)(inPlayer, inTechnology, inUnitClass, inScale,
                                                                          inCount, inOneResource, theCanAfford);
        } else {
            theCall.mAnswer = theCanAfford ? 1.0 : 0.0;
            EEModCallScript(*theHandler, "can_afford", theCall);
            theCanAfford = theCall.mAnswer != 0.0;
        }
    }
    return theCanAfford;
}

bool EEModAskCanConvert(EEComplexUnit* inPriest, EEComplexUnit* inTarget, bool& outShielded, bool inCanConvert)
{
    EEModScriptCall theCall;
    EEModGiveUnit(theCall, inPriest);
    EEModGiveUnit(theCall, inTarget);
    theCall.mAnswerKind = EEModScriptCall::kYesNo;
    bool theCanConvert = inCanConvert;
    // (the interface asks it too, for the pointer: its handlers are not the simulation's, as tech_cost's)
    EEModOutsideSimulation theOutside;
    for (EEModHandler* theHandler = gModHandlers[kModEventCanConvert]; theHandler != NULL;
         theHandler = theHandler->mNext) {
        if (theHandler->mFunction != NULL) {
            theCanConvert = ((EEModCanConvertFunction)theHandler->mFunction)(inPriest, inTarget, outShielded, theCanConvert);
        } else {
            theCall.mAnswer = theCanConvert ? 1.0 : 0.0;
            EEModCallScript(*theHandler, "can_convert", theCall);
            theCanConvert = theCall.mAnswer != 0.0;
        }
    }
    return theCanConvert;
}

long EEModAskSelectionCard(const EEComplexUnit* inUnit, long inUnitClass, long inFamily, long inCategory,
                           unsigned long& outHandlerPlace)
{
    EEModScriptCall theCall;
    EEModGiveUnit(theCall, inUnit);
    EEModGive(theCall, inUnitClass);
    EEModGive(theCall, inFamily);
    EEModGive(theCall, inCategory);
    theCall.mAnswerKind = EEModScriptCall::kWhole;
    long theCard = -1;
    unsigned long thePlace = 0;
    outHandlerPlace = 0;
    EEModOutsideSimulation theOutside;
    for (EEModHandler* theHandler = gModHandlers[kModEventSelectionCard]; theHandler != NULL;
         theHandler = theHandler->mNext) {
        long theAnswer;
        if (theHandler->mFunction != NULL) {
            theAnswer = ((EEModSelectionCardFunction)theHandler->mFunction)(inUnit, inUnitClass, inFamily, inCategory,
                                                                            theCard);
        } else {
            theCall.mAnswer = (double)theCard;
            EEModCallScript(*theHandler, "selection_card", theCall);
            theAnswer = (long)theCall.mAnswer;
        }
        thePlace++;
        if (theAnswer != theCard)
            outHandlerPlace = thePlace;
        theCard = theAnswer;
    }
    return theCard;
}

long EEModAskSelectionCardNumber(const EEComplexUnit* inUnit, long inCount, long inNumber)
{
    EEModScriptCall theCall;
    EEModGiveUnit(theCall, inUnit);
    EEModGive(theCall, inCount);
    theCall.mAnswerKind = EEModScriptCall::kWhole;
    long theNumber = inNumber;
    EEModOutsideSimulation theOutside;
    for (EEModHandler* theHandler = gModHandlers[kModEventSelectionCardNumber]; theHandler != NULL;
         theHandler = theHandler->mNext) {
        if (theHandler->mFunction != NULL) {
            theNumber = ((EEModSelectionCardNumberFunction)theHandler->mFunction)(inUnit, inCount, theNumber);
        } else {
            theCall.mAnswer = (double)theNumber;
            EEModCallScript(*theHandler, "selection_card_number", theCall);
            theNumber = (long)theCall.mAnswer;
        }
    }
    return theNumber;
}

long EEModAskProductionNumber(const EEComplexUnit* inUnit, long inTechnology, long inQueued, bool inMaking,
                              long inNumber)
{
    EEModScriptCall theCall;
    EEModGiveUnit(theCall, inUnit);
    EEModGive(theCall, inTechnology);
    EEModGive(theCall, inQueued);
    EEModGiveYesNo(theCall, inMaking);
    theCall.mAnswerKind = EEModScriptCall::kWhole;
    long theNumber = inNumber;
    EEModOutsideSimulation theOutside;
    for (EEModHandler* theHandler = gModHandlers[kModEventProductionNumber]; theHandler != NULL;
         theHandler = theHandler->mNext) {
        if (theHandler->mFunction != NULL) {
            theNumber = ((EEModProductionNumberFunction)theHandler->mFunction)(inUnit, inTechnology, inQueued,
                                                                               inMaking, theNumber);
        } else {
            theCall.mAnswer = (double)theNumber;
            EEModCallScript(*theHandler, "production_number", theCall);
            theNumber = (long)theCall.mAnswer;
        }
    }
    return theNumber;
}

bool EEModAskCommandMarker(EEComplexUnit* inUnit, long inCommand, bool inShown)
{
    EEModScriptCall theCall;
    EEModGiveUnit(theCall, inUnit);
    EEModGive(theCall, inCommand);
    theCall.mAnswerKind = EEModScriptCall::kYesNo;
    bool theShown = inShown;
    for (EEModHandler* theHandler = gModHandlers[kModEventCommandMarker]; theHandler != NULL;
         theHandler = theHandler->mNext) {
        if (theHandler->mFunction != NULL) {
            theShown = ((EEModCommandMarkerFunction)theHandler->mFunction)(inUnit, inCommand, theShown);
        } else {
            theCall.mAnswer = theShown ? 1.0 : 0.0;
            EEModCallScript(*theHandler, "command_marker", theCall);
            theShown = theCall.mAnswer != 0.0;
        }
    }
    return theShown;
}

// The mods whose handler of unit_limit_step answered a step below 1, logged
static std::set<std::string> sUnitLimitStepRefused;

long EEModAskUnitLimitStep(long inLimit, long inStep)
{
    EEModScriptCall theCall;
    EEModGive(theCall, inLimit);
    theCall.mAnswerKind = EEModScriptCall::kWhole;
    long theStep = inStep;
    EEModOutsideSimulation theOutside;
    for (EEModHandler* theHandler = gModHandlers[kModEventUnitLimitStep]; theHandler != NULL;
         theHandler = theHandler->mNext) {
        long theAnswer;
        if (theHandler->mFunction != NULL) {
            theAnswer = ((EEModUnitLimitStepFunction)theHandler->mFunction)(inLimit, theStep);
        } else {
            theCall.mAnswer = (double)theStep;
            EEModCallScript(*theHandler, "unit_limit_step", theCall);
            theAnswer = (long)theCall.mAnswer;
        }
        // (a step below 1 would list one limit for ever. Logged once for each mod: a list asks again and again)
        if (theAnswer >= 1)
            theStep = theAnswer;
        else if (sUnitLimitStepRefused.insert(theHandler->mModID).second)
            gModManager.Log("%s: its handler of unit_limit_step failed: it answered the step %ld (1 or more)",
                            theHandler->mModID.c_str(), theAnswer);
    }
    return theStep;
}

bool EEModAskCanBuyCivAttribute(long inPlayer, long inAttribute, bool inCanBuy)
{
    unsigned long theCategory;
    unsigned long theLevel;
    gCivilizationManager.SplitAttribute((unsigned short)inAttribute, &theCategory, &theLevel);
    EEModScriptCall theCall;
    EEModGive(theCall, inPlayer);
    EEModGive(theCall, (long)theCategory);
    theCall.mAnswerKind = EEModScriptCall::kYesNo;
    bool theCanBuy = inCanBuy;
    for (EEModHandler* theHandler = gModHandlers[kModEventCanBuyCivAttribute]; theHandler != NULL;
         theHandler = theHandler->mNext) {
        if (theHandler->mFunction != NULL) {
            theCanBuy = ((EEModCanBuyCivAttributeFunction)theHandler->mFunction)(inPlayer, inAttribute, theCanBuy);
        } else {
            theCall.mAnswer = theCanBuy ? 1.0 : 0.0;
            EEModCallScript(*theHandler, "can_buy_civ_attribute", theCall);
            theCanBuy = theCall.mAnswer != 0.0;
        }
    }
    return theCanBuy;
}

void EEModAnnounceUnitActionChanging(EEComplexUnit* inUnit, long inNewAction)
{
    if (gLoadingSavedGame)
        return;
    long theAction = (long)inUnit->GetCommandType();
    EEModScriptCall theCall;
    EEModGiveUnit(theCall, inUnit);
    EEModGive(theCall, theAction);
    EEModGive(theCall, inNewAction);
    for (EEModHandler* theHandler = gModHandlers[kModEventUnitActionChanging]; theHandler != NULL;
         theHandler = theHandler->mNext) {
        if (theHandler->mFunction != NULL)
            ((EEModUnitActionChangingFunction)theHandler->mFunction)(inUnit, theAction, inNewAction);
        else
            EEModCallScript(*theHandler, "unit_action_changing", theCall);
    }
}

// ---- the game's flow

// (its test of a scenario is a game: the game screen is up then)
bool EEModIsEditingScenario()
{
    return EEModIsInScenarioEditor() && !gWorld.mGameScreenActive;
}

// game_started or game_loaded (inName): not while the scenario editor edits its world (nor for a file it loads back
// into it: its quick load, its scenario after a test). The handlers run under the world's write lock, which is not
// taken twice by one thread: it is taken here unless the caller holds it
static void EEModAnnounceGameBegins(const char* inName, bool inLocked)
{
    if (EEModIsEditingScenario())
        return;
    EEModUIGameBegins();
    EEModCommandsGameBegins();
    if (!inLocked)
        gWorld.mLock->WriteLock();
    EEModFireEvent(inName);
    if (!inLocked)
        gWorld.mLock->WriteUnlock();
}

// No test of gLoadingSavedGame in the two: the game announces them where its load is over and the flag false again
// (it is set while a scenario or a campaign loads too: ee/EEModEvents.h)
void EEModAnnounceGameStarted(bool inLocked)
{
    EEModAnnounceGameBegins("game_started", inLocked);
}

void EEModAnnounceGameLoaded(bool inLocked)
{
    EEModAnnounceGameBegins("game_loaded", inLocked);
}

// No test of gLoadingSavedGame: nothing is saved while a game loads. The scenario editor's saves are announced too
void EEModAnnounceGameSaving()
{
    EEModFireEvent("game_saving");
}

void EEModAnnounceTickEnd()
{
    if (gLoadingSavedGame)
        return;
    if (gModHandlers[kModEventTickEnd] != NULL)
        EEModFireEvent("tick_end");
    EEModUITickEnded();
}

// ---- the lobby's key

static int EEModHexDigit(char inDigit)
{
    if (inDigit >= '0' && inDigit <= '9')
        return inDigit - '0';
    if (inDigit >= 'a' && inDigit <= 'f')
        return inDigit - 'a' + 10;
    if (inDigit >= 'A' && inDigit <= 'F')
        return inDigit - 'A' + 10;
    return -1;
}

bool EEModGetLobbyKey(std::string& outBytes)
{
    for (unsigned long i = gModManager.GetActiveCount(); i > 0; i--) {
        if (!gModDatabase.GetFailure(gModManager.GetActive(i - 1).mID).empty())
            continue;   // (a mod whose script failed is gone here as a mod left out is: ee/EEModNative.h)
        std::string theText = gModManager.GetStored(gModManager.GetActive(i - 1), "Lobby", "CDKey");
        if (theText.empty() || theText.size() % 2 != 0)
            continue;
        std::string theBytes;
        for (size_t k = 0; k < theText.size(); k += 2) {
            int theHigh = EEModHexDigit(theText[k]);
            int theLow = EEModHexDigit(theText[k + 1]);
            if (theHigh < 0 || theLow < 0) {
                theBytes.clear();
                break;
            }
            theBytes += (char)(theHigh * 16 + theLow);
        }
        if (theBytes.empty())
            continue;
        outBytes = theBytes;
        return true;
    }
    return false;
}

// The scenario editor's game page. No test of gLoadingSavedGame: the editor fills its pages while a scenario loads
void EEModAnnounceEditorGamePageMade(EESEGamePage* inPage, UIForm* inForm, unsigned long& ioIndex,
                                     GE2DPoint& ioPlace)
{
    EEModScriptCall theCall;
    for (EEModHandler* theHandler = gModHandlers[kModEventEditorGamePageMade]; theHandler != NULL;
         theHandler = theHandler->mNext) {
        if (theHandler->mFunction != NULL)
            ((EEModEditorGamePageMadeFunction)theHandler->mFunction)(inPage, inForm, ioIndex, ioPlace);
        else
            EEModCallScript(*theHandler, "editor_game_page_made", theCall);
    }
}

static void EEModAnnounceEditorGamePage(EEModEventID inEvent, EESEGamePage* inPage)
{
    EEModScriptCall theCall;
    for (EEModHandler* theHandler = gModHandlers[inEvent]; theHandler != NULL; theHandler = theHandler->mNext) {
        if (theHandler->mFunction != NULL)
            ((EEModEditorGamePageFunction)theHandler->mFunction)(inPage);
        else
            EEModCallScript(*theHandler, kModEvents[inEvent].mName, theCall);
    }
}

void EEModAnnounceEditorGamePageLoaded(EESEGamePage* inPage)
{
    EEModAnnounceEditorGamePage(kModEventEditorGamePageLoaded, inPage);
}

void EEModAnnounceEditorGamePageSaved(EESEGamePage* inPage)
{
    EEModAnnounceEditorGamePage(kModEventEditorGamePageSaved, inPage);
}

void EEModAnnounceEditorGamePageClosed(EESEGamePage* inPage)
{
    EEModAnnounceEditorGamePage(kModEventEditorGamePageClosed, inPage);
}

// ---- the scenario editor (ee/EEModEvents.h). Outside the simulation: the editor runs no game

// The call of a made handler of a tab, its function cast to the tab's own type (inPanel: the tab the editor gave)
typedef void (*EEModEditorTabCall)(const EEModHandler& inHandler, void* inPanel, EEUIFScenarioEditor* inEditor,
                                   unsigned long& ioIndex);

static void EEModCallMapMade(const EEModHandler& inHandler, void* inPanel, EEUIFScenarioEditor* inEditor,
                             unsigned long& ioIndex)
{
    ((EEModEditorMapMadeFunction)inHandler.mFunction)(static_cast<EEUIFSEMap*>(inPanel), inEditor, ioIndex);
}

static void EEModCallElevationMade(const EEModHandler& inHandler, void* inPanel, EEUIFScenarioEditor* inEditor,
                                   unsigned long& ioIndex)
{
    ((EEModEditorElevationMadeFunction)inHandler.mFunction)(static_cast<EEUIFSEElevation*>(inPanel), inEditor,
                                                            ioIndex);
}

static void EEModCallTerrainMade(const EEModHandler& inHandler, void* inPanel, EEUIFScenarioEditor* inEditor,
                                 unsigned long& ioIndex)
{
    ((EEModEditorTerrainMadeFunction)inHandler.mFunction)(static_cast<EEUIFSETerrain*>(inPanel), inEditor, ioIndex);
}

static void EEModCallUnitsMade(const EEModHandler& inHandler, void* inPanel, EEUIFScenarioEditor* inEditor,
                               unsigned long& ioIndex)
{
    ((EEModEditorUnitsMadeFunction)inHandler.mFunction)(static_cast<EESEUnit*>(inPanel), inEditor, ioIndex);
}

static void EEModCallEditorMade(const EEModHandler& inHandler, void* inPanel, EEUIFScenarioEditor* inEditor,
                                unsigned long& ioIndex)
{
    ((EEModEditorMadeFunction)inHandler.mFunction)(inEditor, ioIndex);
}

// The scenario editor's made moment inEvent (inTab: the tab's, -1 for editor_made): mod by mod in load order, what the
// mod's scripts declared for it made first (Mods/EEModUI.cpp), then the mod's handlers
static void EEModAnnounceEditorMadeMoment(EEModEventID inEvent, long inTab, void* inPanel,
                                          EEUIFScenarioEditor* inEditor, EEModEditorTabCall inCall,
                                          unsigned long& ioIndex)
{
    EEModOutsideSimulation theOutside;
    EEModUIEditorWalk theWalk(inEditor);   // (the handlers reach the editor by its names before gUIManager has it)
    EEModScriptCall theCall;
    for (unsigned long i = 0; i < gModManager.GetActiveCount(); i++) {
        const EEMod& theMod = gModManager.GetActive(i);
        // (a mod whose script failed has its handlers dropped already; its declarations are left out here)
        if (gModDatabase.GetFailure(theMod.mID).empty()) {
            if (inTab >= 0)
                EEModUIMakeEditorTab(theMod, inTab, inEditor, ioIndex);
            else
                EEModUIMakeEditorKeys(theMod, inEditor);
        }
        for (EEModHandler* theHandler = gModHandlers[inEvent]; theHandler != NULL; theHandler = theHandler->mNext) {
            if (PlatStrICmp(theHandler->mModID.c_str(), theMod.mID.c_str()) != 0)
                continue;
            if (theHandler->mFunction != NULL)
                inCall(*theHandler, inPanel, inEditor, ioIndex);
            else
                EEModCallScript(*theHandler, kModEvents[inEvent].mName, theCall);
        }
    }
}

void EEModAnnounceEditorMapMade(EEUIFSEMap* inPanel, EEUIFScenarioEditor* inEditor, unsigned long& ioIndex)
{
    EEModAnnounceEditorMadeMoment(kModEventEditorMapMade, kEditorTabMap, inPanel, inEditor, &EEModCallMapMade, ioIndex);
}

void EEModAnnounceEditorElevationMade(EEUIFSEElevation* inPanel, EEUIFScenarioEditor* inEditor,
                                      unsigned long& ioIndex)
{
    EEModAnnounceEditorMadeMoment(kModEventEditorElevationMade, kEditorTabElevation, inPanel, inEditor,
                                  &EEModCallElevationMade, ioIndex);
}

void EEModAnnounceEditorTerrainMade(EEUIFSETerrain* inPanel, EEUIFScenarioEditor* inEditor, unsigned long& ioIndex)
{
    EEModAnnounceEditorMadeMoment(kModEventEditorTerrainMade, kEditorTabTerrain, inPanel, inEditor,
                                  &EEModCallTerrainMade, ioIndex);
}

void EEModAnnounceEditorUnitsMade(EESEUnit* inPanel, EEUIFScenarioEditor* inEditor, unsigned long& ioIndex)
{
    EEModAnnounceEditorMadeMoment(kModEventEditorUnitsMade, kEditorTabUnits, inPanel, inEditor, &EEModCallUnitsMade,
                                  ioIndex);
}

void EEModAnnounceEditorMade(EEUIFScenarioEditor* inEditor, unsigned long& ioIndex)
{
    EEModAnnounceEditorMadeMoment(kModEventEditorMade, -1, NULL, inEditor, &EEModCallEditorMade, ioIndex);
}

// The call of a closed handler of a tab
typedef void (*EEModEditorClosedCall)(const EEModHandler& inHandler, void* inPanel, EEUIFScenarioEditor* inEditor);

static void EEModCallMapClosed(const EEModHandler& inHandler, void* inPanel, EEUIFScenarioEditor* inEditor)
{
    ((EEModEditorMapFunction)inHandler.mFunction)(static_cast<EEUIFSEMap*>(inPanel), inEditor);
}

static void EEModCallElevationClosed(const EEModHandler& inHandler, void* inPanel, EEUIFScenarioEditor* inEditor)
{
    ((EEModEditorElevationFunction)inHandler.mFunction)(static_cast<EEUIFSEElevation*>(inPanel), inEditor);
}

static void EEModCallTerrainClosed(const EEModHandler& inHandler, void* inPanel, EEUIFScenarioEditor* inEditor)
{
    ((EEModEditorTerrainFunction)inHandler.mFunction)(static_cast<EEUIFSETerrain*>(inPanel), inEditor);
}

static void EEModCallUnitsClosed(const EEModHandler& inHandler, void* inPanel, EEUIFScenarioEditor* inEditor)
{
    ((EEModEditorUnitsFunction)inHandler.mFunction)(static_cast<EESEUnit*>(inPanel), inEditor);
}

// The scenario editor's closed moment inEvent of the tab inTab: mod by mod in reverse load order, its module's controls
// of the tab taken from the form (the module deletes them in its handler), its handlers, then its scripts' controls of
// the tab taken and deleted (Mods/EEModUI.cpp)
static void EEModAnnounceEditorClosedMoment(EEModEventID inEvent, long inTab, void* inPanel,
                                            EEUIFScenarioEditor* inEditor, EEModEditorClosedCall inCall)
{
    EEModOutsideSimulation theOutside;
    EEModScriptCall theCall;
    for (unsigned long i = gModManager.GetActiveCount(); i-- > 0;) {
        const EEMod& theMod = gModManager.GetActive(i);
        inEditor->RemoveModControls(theMod, inTab, false);
        for (EEModHandler* theHandler = gModHandlers[inEvent]; theHandler != NULL; theHandler = theHandler->mNext) {
            if (PlatStrICmp(theHandler->mModID.c_str(), theMod.mID.c_str()) != 0)
                continue;
            if (theHandler->mFunction != NULL)
                inCall(*theHandler, inPanel, inEditor);
            else
                EEModCallScript(*theHandler, kModEvents[inEvent].mName, theCall);
        }
        inEditor->RemoveModControls(theMod, inTab, true);
    }
}

// (Create Map's chain, below: a map held back in this editor is never made in a later one)
static std::string sCreateMapResumeAfter;
static std::string sCreateMapHeldBy;

void EEModAnnounceEditorMapClosed(EEUIFSEMap* inPanel, EEUIFScenarioEditor* inEditor)
{
    EEModAnnounceEditorClosedMoment(kModEventEditorMapClosed, kEditorTabMap, inPanel, inEditor, &EEModCallMapClosed);
    sCreateMapHeldBy.clear();
    sCreateMapResumeAfter.clear();
}

void EEModAnnounceEditorElevationClosed(EEUIFSEElevation* inPanel, EEUIFScenarioEditor* inEditor)
{
    EEModAnnounceEditorClosedMoment(kModEventEditorElevationClosed, kEditorTabElevation, inPanel, inEditor,
                                    &EEModCallElevationClosed);
}

void EEModAnnounceEditorTerrainClosed(EEUIFSETerrain* inPanel, EEUIFScenarioEditor* inEditor)
{
    EEModAnnounceEditorClosedMoment(kModEventEditorTerrainClosed, kEditorTabTerrain, inPanel, inEditor,
                                    &EEModCallTerrainClosed);
}

void EEModAnnounceEditorUnitsClosed(EESEUnit* inPanel, EEUIFScenarioEditor* inEditor)
{
    EEModAnnounceEditorClosedMoment(kModEventEditorUnitsClosed, kEditorTabUnits, inPanel, inEditor,
                                    &EEModCallUnitsClosed);
}

void EEModAnnounceEditorUnitsUpdate(EESEUnit* inPanel, EEUIFScenarioEditor* inEditor)
{
    EEModOutsideSimulation theOutside;
    EEModScriptCall theCall;
    EEModGiveYesNo(theCall, inPanel->mPlacing);
    for (EEModHandler* theHandler = gModHandlers[kModEventEditorUnitsUpdate]; theHandler != NULL;
         theHandler = theHandler->mNext) {
        if (theHandler->mFunction != NULL)
            ((EEModEditorUnitsFunction)theHandler->mFunction)(inPanel, inEditor);
        else
            EEModCallScript(*theHandler, "editor_units_update", theCall);
    }
}

static bool sAskingUnitListed;   // EEModAskEditorUnitListed is asking its handlers

bool EEModIsAskingEditorUnitListed()
{
    return sAskingUnitListed;
}

bool EEModAskEditorUnitListed(long inUnitClass, long inPalette, long inOwner, bool inListed)
{
    EEModScriptCall theCall;
    EEModGive(theCall, inUnitClass);
    EEModGive(theCall, inPalette);
    EEModGive(theCall, inOwner);
    EEModGiveYesNo(theCall, inListed);
    theCall.mAnswerKind = EEModScriptCall::kYesNo;
    bool theListed = inListed;
    EEModOutsideSimulation theOutside;
    sAskingUnitListed = true;
    for (EEModHandler* theHandler = gModHandlers[kModEventEditorUnitListed]; theHandler != NULL;
         theHandler = theHandler->mNext) {
        if (theHandler->mFunction != NULL) {
            theListed = ((EEModEditorUnitListedFunction)theHandler->mFunction)(inUnitClass, inPalette, inOwner,
                                                                               theListed);
        } else {
            theCall.mArguments[3] = theListed ? 1.0 : 0.0;
            theCall.mAnswer = theListed ? 1.0 : 0.0;
            EEModCallScript(*theHandler, "editor_unit_listed", theCall);
            theListed = theCall.mAnswer != 0.0;
        }
    }
    sAskingUnitListed = false;
    return theListed;
}

// Create Map's chain (EEModAskEditorCreateMap): sCreateMapResumeAfter, the mod a resume asks after (empty: ask from
// the first), and sCreateMapHeldBy, the mod that holds the map back now (empty: none); both let go as the editor
// closes (EEModAnnounceEditorMapClosed)

bool EEModAskEditorCreateMap(EEUIFSEMap* inPanel, long inKind, long inSize)
{
    const std::string theAfter = sCreateMapResumeAfter;
    sCreateMapResumeAfter.clear();
    sCreateMapHeldBy.clear();
    EEModScriptCall theCall;
    EEModGive(theCall, inKind);
    EEModGive(theCall, inSize);
    EEModGiveYesNo(theCall, true);
    theCall.mAnswerKind = EEModScriptCall::kYesNo;
    const unsigned long theFirst = theAfter.empty() ? 0 : EEModLoadPlace(theAfter) + 1;
    EEModOutsideSimulation theOutside;
    for (EEModHandler* theHandler = gModHandlers[kModEventEditorCreateMap]; theHandler != NULL;
         theHandler = theHandler->mNext) {
        if (EEModLoadPlace(theHandler->mModID) < theFirst)
            continue;
        bool theCreate;
        if (theHandler->mFunction != NULL) {
            theCreate = ((EEModEditorCreateMapFunction)theHandler->mFunction)(inPanel, inKind, inSize, true);
        } else {
            theCall.mAnswer = 1.0;
            EEModCallScript(*theHandler, "editor_create_map", theCall);
            theCreate = theCall.mAnswer != 0.0;
        }
        if (!theCreate) {
            sCreateMapHeldBy = theHandler->mModID;
            return false;
        }
    }
    return true;
}

bool EEModResumeEditorCreateMap(const EEMod& inMod)
{
    EEUIFScenarioEditor* theEditor = gUIManager != NULL ? gUIManager->GetScenarioEditorForm() : NULL;
    if (theEditor == NULL || sCreateMapHeldBy.empty()
        || PlatStrICmp(sCreateMapHeldBy.c_str(), inMod.mID.c_str()) != 0) {
        gModManager.Log("%s: the scenario editor: Create Map let go, but the mod holds no map back", inMod.mID.c_str());
        return false;
    }
    sCreateMapHeldBy.clear();
    sCreateMapResumeAfter = inMod.mID;
    theEditor->CreateMapAgain();
    sCreateMapResumeAfter.clear();
    return true;
}

bool EEModAskEditorCanPlace(long inUnitClass, long inPlayer, long inX, long inY, bool inCanPlace)
{
    EEModScriptCall theCall;
    EEModGive(theCall, inUnitClass);
    EEModGive(theCall, inPlayer);
    EEModGive(theCall, inX);
    EEModGive(theCall, inY);
    theCall.mAnswerKind = EEModScriptCall::kYesNo;
    bool theCanPlace = inCanPlace;
    EEModOutsideSimulation theOutside;
    for (EEModHandler* theHandler = gModHandlers[kModEventEditorCanPlace]; theHandler != NULL;
         theHandler = theHandler->mNext) {
        if (theHandler->mFunction != NULL) {
            theCanPlace = ((EEModEditorCanPlaceFunction)theHandler->mFunction)(inUnitClass, inPlayer, inX, inY,
                                                                               theCanPlace);
        } else {
            theCall.mAnswer = theCanPlace ? 1.0 : 0.0;
            EEModCallScript(*theHandler, "editor_can_place", theCall);
            theCanPlace = theCall.mAnswer != 0.0;
        }
    }
    return theCanPlace;
}

bool EEModAskEditorPaintTile(long inX, long inY, bool inPaint)
{
    // (the tile's corners are the mesh's points x, y to x + 1, y + 1)
    const GETerrainMesh& theMesh = gWorld.mMap->mTerrainMesh;
    const float theCorners[4] = {theMesh.GetZ(inX, inY), theMesh.GetZ(inX + 1, inY), theMesh.GetZ(inX, inY + 1),
                                 theMesh.GetZ(inX + 1, inY + 1)};
    float theLowest = theCorners[0];
    float theHighest = theCorners[0];
    for (long i = 1; i < 4; i++) {
        if (theCorners[i] < theLowest)
            theLowest = theCorners[i];
        if (theCorners[i] > theHighest)
            theHighest = theCorners[i];
    }
    const float theHeight = (float)theMesh.GetMeshZ((float)inX + 0.5f, (float)inY + 0.5f);
    const float theSlope = theHighest - theLowest;
    const bool theCliff = gWorld.mMap->GetTile(inX, inY)->GetTerrainType() == kTerrainCliff;
    EEModScriptCall theCall;
    EEModGive(theCall, inX);
    EEModGive(theCall, inY);
    EEModGiveNumber(theCall, theHeight);
    EEModGiveNumber(theCall, theSlope);
    EEModGiveYesNo(theCall, theCliff);
    theCall.mAnswerKind = EEModScriptCall::kYesNo;
    bool thePaint = inPaint;
    EEModOutsideSimulation theOutside;
    for (EEModHandler* theHandler = gModHandlers[kModEventEditorPaintTile]; theHandler != NULL;
         theHandler = theHandler->mNext) {
        if (theHandler->mFunction != NULL) {
            thePaint = ((EEModEditorPaintTileFunction)theHandler->mFunction)(inX, inY, theHeight, theSlope, theCliff,
                                                                             thePaint);
        } else {
            theCall.mAnswer = thePaint ? 1.0 : 0.0;
            EEModCallScript(*theHandler, "editor_paint_tile", theCall);
            thePaint = theCall.mAnswer != 0.0;
        }
    }
    return thePaint;
}

void EEModAnnounceEditorRightDrag(float inX, float inY, float inFacing)
{
    EEModScriptCall theCall;
    EEModGiveNumber(theCall, inX);
    EEModGiveNumber(theCall, inY);
    EEModGiveNumber(theCall, inFacing);
    EEModOutsideSimulation theOutside;
    for (EEModHandler* theHandler = gModHandlers[kModEventEditorRightDrag]; theHandler != NULL;
         theHandler = theHandler->mNext) {
        if (theHandler->mFunction != NULL)
            ((EEModEditorRightDragFunction)theHandler->mFunction)(inX, inY, inFacing);
        else
            EEModCallScript(*theHandler, "editor_right_drag", theCall);
    }
}

const char* const kModEditorActionNames[kModEditorActionCount] = {
    "other", "place_unit", "place_wall", "place_gate", "delete_units", "move_units", "rotate_units", "paint_area",
    "paint_elevation", "paint_mountains", "paint_terrain", "create_blank_map", "create_random_map", "undo", "redo",
    "quick_save_load", "quick_save", "save", "test", "exit", "place_units_at"};

// Each kind's class (kModEditorActionOther has none): an action is of the kind its class is exactly
static const std::type_info* const kEditorActionTypes[kModEditorActionCount] = {
    NULL, &typeid(EESEAPlaceUnit), &typeid(EESEAPlaceWall), &typeid(EESEAPlaceGate), &typeid(EESEADeleteUnit),
    &typeid(EESEAMoveUnit), &typeid(EESEARotateUnits), &typeid(EESEAPaintArea), &typeid(EESEAPaintElevation),
    &typeid(EESEAPaintMoutains), &typeid(EESEAPaintTerrain), &typeid(EESEACreateBlankMap),
    &typeid(EESEACreateRandomMap), &typeid(EEAUndo), &typeid(EEARedo), &typeid(EESEAQuickSaveLoad),
    &typeid(EESEAQuickSaveScenario), &typeid(EESEASaveScenario), &typeid(EESEATestScenario),
    &typeid(EESEAExitScenario), &typeid(EESEAPlaceUnitsAt)};

// One handler of editor_action told of the action inAction of the kind inKind (EEModAnnounceEditorAction)
static void EEModCallEditorAction(const EEModHandler& inHandler, EEAction* inAction, long inKind, bool inDone,
                                  EEModScriptCall& ioCall)
{
    if (inHandler.mFunction != NULL)
        ((EEModEditorActionFunction)inHandler.mFunction)(inAction, inKind, inDone);
    else
        EEModCallScript(inHandler, "editor_action", ioCall);
}

void EEModAnnounceEditorAction(EEAction* inAction, bool inDone)
{
    long theKind = kModEditorActionOther;
    for (long i = kModEditorActionOther + 1; i < kModEditorActionCount; i++) {
        if (typeid(*inAction) == *kEditorActionTypes[i]) {
            theKind = i;
            break;
        }
    }
    EEModScriptCall theCall;
    EEModGive(theCall, theKind);
    EEModGiveYesNo(theCall, inDone);
    EEModOutsideSimulation theOutside;
    if (!inDone) {
        // (before: the handlers in load order)
        for (EEModHandler* theHandler = gModHandlers[kModEventEditorAction]; theHandler != NULL;
             theHandler = theHandler->mNext)
            EEModCallEditorAction(*theHandler, inAction, theKind, inDone, theCall);
        return;
    }
    // (done: the mods in reverse, as the editor's closed moments, so that stacked mods nest)
    for (unsigned long i = gModManager.GetActiveCount(); i-- > 0;) {
        const EEMod& theMod = gModManager.GetActive(i);
        for (EEModHandler* theHandler = gModHandlers[kModEventEditorAction]; theHandler != NULL;
             theHandler = theHandler->mNext) {
            if (PlatStrICmp(theHandler->mModID.c_str(), theMod.mID.c_str()) == 0)
                EEModCallEditorAction(*theHandler, inAction, theKind, inDone, theCall);
        }
    }
}

// ---- the camera and the frames

bool EEModAskCameraFollowEnds(const EEUnit* inUnit, bool inEnds)
{
    EEModScriptCall theCall;
    EEModGiveUnit(theCall, inUnit);
    theCall.mAnswerKind = EEModScriptCall::kYesNo;
    bool theEnds = inEnds;
    EEModOutsideSimulation theOutside;
    for (EEModHandler* theHandler = gModHandlers[kModEventCameraFollowEnds]; theHandler != NULL;
         theHandler = theHandler->mNext) {
        if (theHandler->mFunction != NULL) {
            theEnds = ((EEModCameraFollowEndsFunction)theHandler->mFunction)(inUnit, theEnds);
        } else {
            theCall.mAnswer = theEnds ? 1.0 : 0.0;
            EEModCallScript(*theHandler, "camera_follow_ends", theCall);
            theEnds = theCall.mAnswer != 0.0;
        }
    }
    return theEnds;
}

float EEModAskCameraPitch(float inZoom, long inMode, float inPitch)
{
    if (sCameraPitchAsked.mAsked && sCameraPitchAsked.mZoom == inZoom && sCameraPitchAsked.mMode == inMode &&
        sCameraPitchAsked.mPitch == inPitch)
        return sCameraPitchAsked.mAnswer;
    EEModScriptCall theCall;
    EEModGiveNumber(theCall, inZoom);
    EEModGive(theCall, inMode);
    theCall.mAnswerKind = EEModScriptCall::kNumber;
    float thePitch = inPitch;
    EEModOutsideSimulation theOutside;
    for (EEModHandler* theHandler = gModHandlers[kModEventCameraPitch]; theHandler != NULL;
         theHandler = theHandler->mNext) {
        if (theHandler->mFunction != NULL) {
            thePitch = ((EEModCameraPitchFunction)theHandler->mFunction)(inZoom, inMode, thePitch);
        } else {
            theCall.mAnswer = thePitch;
            EEModCallScript(*theHandler, "camera_pitch", theCall);
            thePitch = (float)theCall.mAnswer;
        }
    }
    sCameraPitchAsked.mAnswer = thePitch;
    sCameraPitchAsked.mZoom = inZoom;
    sCameraPitchAsked.mMode = inMode;
    sCameraPitchAsked.mPitch = inPitch;
    sCameraPitchAsked.mAsked = true;
    return thePitch;
}

void EEModAnnounceFrameShown(float inMilliseconds)
{
    if (gLoadingSavedGame)
        return;
    EEModScriptCall theCall;
    EEModGiveNumber(theCall, inMilliseconds);
    EEModOutsideSimulation theOutside;
    for (EEModHandler* theHandler = gModHandlers[kModEventFrameShown]; theHandler != NULL;
         theHandler = theHandler->mNext) {
        if (theHandler->mFunction != NULL)
            ((EEModFrameShownFunction)theHandler->mFunction)(inMilliseconds);
        else
            EEModCallScript(*theHandler, "frame_shown", theCall);
    }
}

bool EEModPollInterfaceInput(bool inMovie)
{
    bool theSkip = false;
    EEModOutsideSimulation theOutside;
    for (auto* theHandler = gModHandlers[kModEventInterfaceInput]; theHandler; theHandler = theHandler->mNext)
        if (theHandler->mFunction != NULL)
            theSkip |= reinterpret_cast<EEModInterfaceInputFunction>(theHandler->mFunction)(inMovie);
    return theSkip;
}

void EEModDrawInterfaceOverlay(UIForm* inForm, GERasterizer* inRasterizer, unsigned long inScreen)
{
    EEModOutsideSimulation theOutside;
    for (auto* theHandler = gModHandlers[kModEventInterfaceOverlay]; theHandler; theHandler = theHandler->mNext)
        reinterpret_cast<EEModInterfaceOverlayFunction>(theHandler->mFunction)(inForm, inRasterizer, inScreen);
}

bool EEModWantLobbyKey(std::string& outBytes)
{
    if (EEModGetLobbyKey(outBytes))
        return true;
    if (gModManager.GetActiveCount() == 0)
        return false;
    {
        EEModOutsideSimulation theOutside;
        EEModFireEvent("lobby_key_needed");
    }
    return EEModGetLobbyKey(outBytes);
}
