// EEModPlayers: a player's civilization and technologies as a mod asks them, a script's ee.player (new unit, not in
// the original game; Mods/EEModPlayers.cpp).
//
// A player is named by its number, as a handler is given it (nature is 0). What a mod reads of it:
//   - its civilization's name, as the game shows it (in the player's language: a script is given it in UTF-8);
//   - the premade civilization it is, by the premade's file name (dbpremadecivs: "Great Britain" in every language),
//     which the civilization is when it has the premade's name and upgrades (EECivilizationManager's own test,
//     MatchesPremadeCivilization); none for a civilization the player made;
//   - a technology's state: whether the player researched it, whether it is shown to the player, and whether it is
//     available to the player now.
//
// "Shown" is the scenario editor's switch of a technology for one player (EETechTreeNode::mScenEditorObsoleted, a
// technology's obsoleted_by_default sets it at the start): a hidden technology is never available (GetIsAvailable),
// the AI does not research it, and a saved game carries the switch for each player. A mod turns it as the editor
// does, with its cascade: hiding a technology hides the ones that need it, showing one shows the ones it needs. What
// it changes past the editor's, for a game under way:
//   - hidden, a technology that makes a unit has that unit taken out of the player's queues (as a trigger that takes
//     a technology away does: EESMEffect);
//   - shown, a technology has the prerequisites the player researched while it was hidden met, so that one shown
//     late (a civilization chosen during the game) becomes available; and a building's media loaded, as a trigger
//     that gives a technology loads them; and the technology of a unit the player has in place of another
//     (ee/EEModCivilizations.h) left hidden, its unit made by the replaced one's technology.
// And a mod converts a player's units of one unit class to another, as an upgrade's event does (its effect of kind
// 19, ConvertEventUnits: the units, the queued ones and the upgrades bought for the class).
//
// And a mod researches a player's technology, as a research completes (the technology's prerequisites and age are
// the mod's to judge: it is made available and researched), and takes the player to a later age, each age between
// researched in turn as the game's age-up does (its event, the new buildings' looks, epoch_advanced). It reads the
// player's stockpile of each resource and spends from it, and whether the player is a computer's.
//
// A change is the simulation's: refused from a handler that is not the simulation's (EEModIsOutsideSimulation,
// ee/EEModEvents.h) and in the scenario editor, whose technologies are the scenario's.
#ifndef EE_MODPLAYERS_H
#define EE_MODPLAYERS_H

#include <string>

class EEPlayer;

// The player of that number -> NULL when the game has none
EEPlayer* EEModFindPlayer(long inPlayer);
// Whether the game has a player of that number
bool EEModHasPlayer(long inPlayer);
// The player's civilization's name, UTF-8 -> false when there is no such player
bool EEModGetCivilization(long inPlayer, std::string& outName);
// The premade civilization the player's is, its file name in UTF-8 -> false when it is none (or no such player)
bool EEModGetPremadeCivilization(long inPlayer, std::string& outFile);
// The player's technology of that id: whether it is researched and whether it is shown -> false when the player has
// no technology of that id
bool EEModGetTechnologyState(long inPlayer, long inID, bool& outIsResearched, bool& outIsShown);
// Whether the player's technology of that id is available now, to research or build, as the game's buttons ask it
// (EETechTreeNode::GetIsAvailable: the mods' age_gate handlers asked too) -> false when the player has no technology
// of that id
bool EEModGetTechnologyAvailable(long inPlayer, long inID, bool& outIsAvailable);
// The player's technology of that id hidden or shown (the header) -> false and why not when it is refused
bool EEModShowTechnology(long inPlayer, long inID, bool inIsShown, std::string& outWhy);
// The player's technology of that id researched now -> false and why not when it is refused (a unit's technology,
// which is built, not researched: the hook age_gate makes one available early; a hidden or obsolete technology). One
// already researched is no refusal
bool EEModResearchTechnology(long inPlayer, long inID, std::string& outWhy);
// The player taken to the epoch of that number in the game (its place in the chain), each epoch before it it has not
// researched researched first -> false and why not when it is refused (an epoch past the game's last). The player's
// own epoch or an earlier one is no refusal
bool EEModResearchEpoch(long inPlayer, long inEpoch, std::string& outWhy);
// A script's research: inID a technology's id or an epoch's number in the game, or an epoch's stable id
// (inIsStableEpoch: a script's epoch, ee.epochs.iron) -> the two above
bool EEModResearch(long inPlayer, long inID, bool inIsStableEpoch, std::string& outWhy);
// The player's epoch, its number in the game -> -1 when there is no such player
long EEModGetEpoch(long inPlayer);
// Whether the player is a computer's (nature, player 0, is) -> false when there is no such player
bool EEModIsComputer(long inPlayer);
// The player's stockpile of the resource (kResourceFood .. kResourceIron) -> false when there is no such player
bool EEModGetResource(long inPlayer, long inResource, long& outAmount);
// The amounts inAmounts (food, wood, stone, gold, iron, each 0 or more) taken from the player's stockpiles, all or
// none -> false and why not when it is refused (outIsShort: refused because one stockpile has too little)
bool EEModSpendResources(long inPlayer, const long inAmounts[5], bool& outIsShort, std::string& outWhy);
// The player's units of the unit class inFrom converted to inTo -> false and why not when it is refused (a player
// with no unit of the class is no refusal: its queues and upgrades are still converted)
bool EEModConvertUnits(long inPlayer, long inFrom, long inTo, std::string& outWhy);
// The kind of the game being played, as it began (the world's copy of the game options, saved with the game, the
// same on every machine of the game): "campaign" a campaign's scenario, "scenario" another scenario, "random_map" a
// random map. A saved game is the kind it was when it was saved. Read while a game runs (a script's ee.game.kind)
const char* EEModGetGameKind();

#endif
