// EEModCommands: a mod's commands, what a player asks of the game from a mod's screen (new unit, not in the original
// game; Mods/EEModCommands.cpp).
//
// A handler of a mod's screen (ee.ui.on) runs on one machine, for the player who clicked: what it changes is that
// machine's alone, so it writes nothing of the game (ee/EEModProperties.h refuses it). What the player asks of the game
// it sends instead, as the game's own buttons send theirs: a command, a game message (kMessageModCommand,
// ee/EEModJoin.h) the game puts into a tick, which every machine of the game runs at that tick, in the same order. The
// mod's handler of the command runs then, the simulation's on every machine alike, and writes the game's values (the
// saved property store, the players, the units):
//
//     ee.command("research", function(player, tech) ... end)   while the scripts first run: the handler
//     ee.ui.send("research", 3)                                 from a handler of ee.ui.on: the command sent
//     ee.ui.on("Tech Tree", "command", function() ... end)      the screen after a command of the mod has run
//
// A command carries the player who sent it (the handler's first argument: the slot the message came from, never what
// the sender wrote) and up to kModCommandValues values, each a whole number, a number, true / false or a text (of
// kLongestCommandText bytes at most), in one message of at most kLongestCommandMessage bytes: the engine takes an
// input into a tick only when it fits the tick's datagram. Its name is the mod's own: two mods' commands of one name
// are two commands. Only a simulation mod has commands: a cosmetic mod may run on one machine of a game and not on
// another. A command is a player's input as a unit's order is: it counts against the ten a second the engine sends.
//
// The screen's handlers and the command's share the mod's script state: what a screen's handler writes of the
// script's own values (a global, an upvalue) is this machine's alone, so a command's handler reads none of it, but
// the values the command carries and the game's.
#ifndef EE_EEMODCOMMANDS_H
#define EE_EEMODCOMMANDS_H

#include <string>
#include <vector>

class NEMessage;

const unsigned long kModCommandValues = 5;     // the values a command carries besides its player
const unsigned long kLongestCommandName = 64;  // a command's name, a mod's id: bytes at most
const unsigned long kLongestCommandText = 255; // a text value: bytes at most
const unsigned long kLongestCommandMessage = 0x200;

// A value a command carries
struct EEModCommandValue {
    enum Kind { kWhole = 1, kNumber = 2, kYesNo = 3, kText = 4 };
    unsigned char mKind;
    double mValue;                          // a yes / no as 1 or 0
    std::string mText;                      // kText's
};

// The command inName of the mod inModID handled by the function inReference of its script state inState (while its
// scripts first run) -> false with outError
bool EEModAddCommand(const std::string& inModID, const std::string& inName, void* inState, int inReference,
                     std::string& outError);
// Every command forgotten (the scripts' states close: EEModCloseScripts)
void EEModDropCommands();
// The mod's command sent from this machine's player with the values inValues, into the game's next tick -> false with
// outError (no such command, no game in play), or false with none: the engine dropped it (past ten inputs a second,
// a game of several machines paused)
bool EEModSendCommand(const std::string& inModID, const std::string& inName,
                      const std::vector<EEModCommandValue>& inValues, std::string& outError);
// How many commands of the mod inModID have run in this game's ticks (the screens see a new one by it: ee/EEModUI.h)
unsigned long EEModCommandsRun(const std::string& inModID);
// A game begins (game_started, game_loaded: ee/EEModEvents.h): the counts start over
void EEModCommandsGameBegins();
// The command's handler called (Mods/EEModScript.cpp): its mod's script state locked, the simulation's, with the
// sending player's number and the values
void EEModCallCommand(void* inState, int inReference, const std::string& inModID, const char* inLabel, long inPlayer,
                      const std::vector<EEModCommandValue>& inValues);
// A received message of the kind kMessageModCommand made (EERegisterMessageClasses, ee/EEModJoin.h)
NEMessage* EEModBuildCommandMessage(unsigned char* inMemory);

#endif
