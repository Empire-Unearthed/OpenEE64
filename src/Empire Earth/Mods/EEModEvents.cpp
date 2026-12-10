// EEModEvents: the table of the events a mod can act on, their handlers and their announcing, and the lobby's key a
// mod keeps (new unit, not in the original game; ee/EEModEvents.h).
#include <windows.h>
#include <string.h>

#include <string>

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
#include "ee/EEModCivilizations.h"
#include "ee/EEModCommands.h"
#include "ee/EEModEvents.h"
#include "ee/EEModManager.h"
#include "ee/EEModUI.h"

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

const EEModEvent* EEModFindEvent(const char* inName)
{
    for (unsigned long i = 0; i < kModEventCount; i++) {
        if (strcmp(kModEvents[i].mName, inName) == 0)
            return &kModEvents[i];
    }
    return NULL;
}

// A mod's place in the load order -> past the last when it is not running
static unsigned long EEModLoadPlace(const std::string& inModID)
{
    unsigned long i;
    for (i = 0; i < gModManager.GetActiveCount(); i++) {
        if (PlatStrICmp(gModManager.GetActive(i).mID.c_str(), inModID.c_str()) == 0)
            break;
    }
    return i;
}

bool EEModAddHandler(const EEMod& inMod, const char* inName, EEModFunction inFunction, void* inState, int inReference)
{
    const EEModEvent* theEvent = EEModFindEvent(inName);
    if (theEvent == NULL)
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

// Whether the scenario editor has its world open to edit it: no game runs (its test of a scenario is a game: the game
// screen is up then)
static bool EEModIsEditingScenario()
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
