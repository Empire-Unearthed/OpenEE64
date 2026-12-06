// EEModJoin: the mods of a game with other players (new unit, not in the original game; Mods/EEModJoin.cpp).
//
// Who may join is first the original's check, of the version text and join checksum a player presents: those of a
// retail install, whatever mods run (ee/EEJoinIdentity.h). So retail players and ours meet, and our mods are checked
// apart, on a channel a retail game does not read.
//
// Our players' join request. In the lobby, a join request carries the original's fields (the version text and the
// join checksum, EELobbyGame::GetJoinGameRequestHook) and, after them, a marker and the player's simulation mods'
// checksum (EEModWriteJoinRequest; EEModManager::GetModsChecksum: their ids and versions, their Startup settings and
// their registrations, in load order), then the digests of his synced files (ee/EEModSync.h: so that the host sends
// only those he lacks). A retail host reads the original's fields and nothing after them. Ours, once
// the original's check has passed (EELobbyGame::HandleJoinGameRequestHook), reads what follows
// (EEModReadJoinRequest): a request with no marker is a retail player's, taken whatever mods the host runs (he plays
// the retail game the identity says); one with it is one of ours, refused as for other files when the mods' checksum
// is not the host's. The host keeps, by name, which players' last join request was one of ours (EEModIsOurPlayer).
// Only the lobby's join is checked so: a player who connects without the lobby (EEServer::ProcessConnectionRequest
// alone: a test's direct join) is checked by the original's fields only.
//
// A refused player is told what differs. The lobby's answer to a refused join (LobbyGame::HandleJoinRequest) carries,
// after a refusal for a wrong version or other files, the names and versions of the host's running simulation mods
// and their checksum (EEModWriteJoinRefusal); a retail game reads the refusal and nothing after it, and a retail host
// sends nothing after it. The refused player's game reads what follows (EEModReadJoinRefusal), and the lobby's text
// for those two refusals (EELobbyGame::GetStatusStringHook) then says what differs (EEModJoinRefusalText): from a
// retail host, which refused every identity the game presents (EEModJoinRefusedByRetailHost: StagingLogic::JoinGame
// asks again with the next before that), the versions it tried; from one of ours with the same mods' checksum, that
// the mods match and the game itself differs; else the host's simulation mods and its own, and with the same names
// and versions, that they are not the same mods (which of their files or settings differs is not looked for). The
// text's lines are English, after the lobby's own sentence in the install's language: the game has no strings of its
// own (its language table is the original's, its lobby texts the install's).
//
// The host's settings for the game. The settings of a running simulation mod that apply at once (not Startup) are no
// part of the mods' checksum: as a player joins (EEServer::ProcessConnectionRequest), the host sends him, after the
// game's options, its values of them (EEModSendHostSettings: the message kMessageModSettings, a kind neither original
// game has), only when it has such settings. They go in as many messages as they need, each at most 0x200 bytes: the
// engine takes an input into a tick only when it fits the tick's datagram, and one that never fits would hold up
// every input after it. A value longer than the room a message has left goes in pieces, cut between characters, each
// piece with its mod's id and key and a byte that says the value goes on; the joining player puts the pieces
// together. So a setting of any length is sent (a mod's Id and a setting's key are at most EEModManager::kLongestName
// characters, so a piece always has room). The joining player's game takes them (EEModManager::SetHostSettings) from
// the host only, and only before the game has loaded (EEClient::mHasLoaded): from then on the game's threads read
// the values with no lock, and the values a game plays never change. His own values are never written over. They
// are his own again once a game he hosts or plays alone starts (the host's own join), a join begins (EEClient's
// constructor) or the main menu opens (EEModEndHostSettings). A save made while playing the host's values does not
// record them yet: the saved game's mods block holds the mods, not their values.
//
// The settings message must never reach a retail player, nor one be taken from him. The host sends it only to a
// player whose lobby join was one of ours (EEModIsOurPlayer), and the kind is registered only when a simulation mod
// runs this start (EERegisterMessageClasses, which EEModDatabase::Start runs after EEModManager::Startup), and made by
// the game's own factory again when every simulation mod was left out since: with none a received one is the
// original's unknown kind.
#ifndef EE_EEMODJOIN_H
#define EE_EEMODJOIN_H

#include <string>

namespace WONAPI {
class ReadBuffer;
class WriteBuffer;
}

// The mod layer's messages (EERegisterMessageClasses registers them with the game's message kinds, ee/EEMessage.h):
// the last of the game's range 0x41..0xfd, kinds neither original game sends or knows. The host's settings for a
// joining player (below); a player's made civilization's tags (ee/EEModCivilizations.h); the host's synced files for
// a joining player (kMessageModFiles = 0xfb, ee/EEModSync.h)
enum { kMessageModSettings = 0xfd, kMessageCivilizationTags = 0xfc };

// The host: its running simulation mods' settings that apply at once sent to the player of the slot inSlot -> how
// many messages (0 when it has none: nothing is sent)
unsigned long EEModSendHostSettings(unsigned char inSlot);
// The player's own settings back (nothing when the game does not play the host's)
void EEModEndHostSettings();

// The player: after a join request's original fields, the marker and its simulation mods' checksum
void EEModWriteJoinRequest(WONAPI::WriteBuffer& outBuffer);
// The host: what follows a join request's original fields, from the player named inName (the lobby's name, in the
// game's form) -> 0 to take him, 10002 (the original's refusal for other files) when he is one of ours whose
// simulation mods are not the host's. Records whether he is one of ours.
short EEModReadJoinRequest(WONAPI::ReadBuffer& inBuffer, const char* inName);
// The host: whether the player named inName sent one of ours as his last join request
bool EEModIsOurPlayer(const char* inName);

// The host: after a refused join's status inStatus, a wrong version or other files, the names and versions of its
// running simulation mods and their checksum (for any other refusal nothing: the original's answer)
void EEModWriteJoinRefusal(WONAPI::WriteBuffer& outBuffer, short inStatus);
// The refused player: what the host's answer holds after the status (nothing: a retail host)
void EEModReadJoinRefusal(WONAPI::ReadBuffer& inBuffer);
// Whether the host of the last refused join is a retail game (nothing followed its refusal)
bool EEModJoinRefusedByRetailHost();
// The lines added to the lobby's text for a refused join: what differs, the versions or the mods -> empty when the
// host is one of ours and neither side runs a simulation mod
std::string EEModJoinRefusalText();

// The online lobby's community the game logs into: a running simulation mod's (mod.ini's Community,
// EEModManager::GetCommunity) -> inGameOwn when none states one
std::wstring EEModLobbyCommunity(const wchar_t* inGameOwn);

#endif
