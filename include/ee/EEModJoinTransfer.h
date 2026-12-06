// EEModJoinTransfer: the join package between a host of ours and a joining player of ours, on the game's own socket
// (new unit, not in the original game; Mods/EEModJoinTransfer.cpp; the package's bytes and its two sides:
// ee/EEModJoinWire.h).
//
// Who gets one. In the lobby, a host of ours answers a join from one of our players (EEModIsOurPlayer) with 5 bytes
// after the original's answer (EEModWriteJoinReply): the marker, and whether it runs a simulation mod, in which case
// it will offer him a package. The joining player reads them (EEModReadJoinReply); a retail host sends nothing there,
// and a retail player is sent nothing there. As he connects to the game (EEServer::ProcessConnectionRequest) the
// host makes his package (EEModOpenJoinTransfer): its settings that apply at once, then its synced files, the bytes
// of only those his join request did not list (ee/EEModSync.h). A connection request he sends again keeps the
// package and its id.
//
// How it goes. Raw datagrams on the game's socket, to his slot alone, outside the communications ticks: nothing is
// queued for a tick, no other player sees a byte, and the ticks' 350 ms and their size do not limit it. The joining
// player asks and the host only answers. His game asks for the first piece as the host's datagrams come (its ticks
// among them), again after each wait until it comes; then for the pieces after it, keeping a window of them asked for,
// and again for those missing once nothing came for a wait. The host sends the pieces asked for, at most a window of
// them an ask, and drops the package when he says it came (or failed), when he asked for far more than lost pieces
// would need, or after 120 s with nothing from him. The host's side runs on its connection thread (its hook in
// NESynchronousServer::ProcessPendingPlayerInputs), the player's on his receive thread (the hook in
// NESynchronousClient::Receive): each sends only as a datagram comes, through the connection the engine hands it.
//
// When it must be there. The game is made (EEModSealSyncedFiles, before EEGameState::Create) only once the package
// is whole and its digest is right: the loading thread waits for it, at most 15 s with nothing new and 120 s in all;
// the other players wait at their loading screens meanwhile, as for any slow player. Usually it is whole long before:
// a few datagrams when he has the host's files, about a second for 150 KB. When it does not come, or is not right, he
// leaves the game as it loads with the game's message (mod_sync_failed), rather than play other files or settings
// than the others. A joining player who was told no package comes plays his own files and settings.
//
// A retail game never receives a byte of this: the host sends a piece only in answer to a REQUEST, which no retail
// game sends, and a player asks only a host whose lobby answer was ours. Neither original game has the kinds 0xfe and
// 0xff, which its factory drops without a word (NEMessage::ConvertMemoryToMessage).
#ifndef EE_EEMODJOINTRANSFER_H
#define EE_EEMODJOINTRANSFER_H

#include <string>
#include <vector>

namespace WONAPI {
class ReadBuffer;
class WriteBuffer;
}

// The engine's two hooks set, when a simulation mod runs (EERegisterMessageClasses): they take the kinds 0xfe and 0xff
void EEModInstallJoinTransfer();

// The host: after a lobby join's answer to the player named inName (the lobby's name, in the game's form), the
// marker and whether a package comes, when he is one of ours (else nothing: the original's answer)
void EEModWriteJoinReply(WONAPI::WriteBuffer& outBuffer, const char* inName);
// The host: the joining player of the slot inSlot, named inName, connects -> his package made, when he is one of ours
// and a simulation mod runs (else nothing)
void EEModOpenJoinTransfer(unsigned char inSlot, const char* inName);
// The host's settings that apply at once, as a package's section (ee/EEModJoinWire.h) -> outLeftOut: a line for each
// one beyond the section's limits, left out
std::string EEModEncodeHostSettings(std::vector<std::string>& outLeftOut);

// The joining player: what follows the lobby join's answer (nothing: a retail host)
void EEModReadJoinReply(WONAPI::ReadBuffer& inBuffer);
// The joining player: a lobby join's connection begins (EELobbyJoinGame): what an earlier host sent is forgotten
// (EEModEndHostSettings), and the answer's word stands: whether the host is ours, whether a package comes
void EEModBeginLobbyJoin();
// Whether this game's host is one of ours: this PC is the host, or the lobby's answer said so
bool EEModHostIsOurs();
// The joining player: the game moved to another player's host (EEAServerMigration::Virtual4), who is not known to be
// one of ours: EEModHostIsOurs is false from then on (a player promoted to host needs nothing: it is the host)
void EEModForgetHostIsOurs();
// What a transfer holds forgotten, the host's and the joining player's (EEModEndSyncedFiles' places)
void EEModEndJoinTransfer();
// The joining player, as the game is made: the host's package waited for and taken, its settings set
// (EEModManager::SetHostSettings) and its synced files' stream given -> false when it did not come whole and right
// (outWhy says why, for the player); outCame whether one came, outFiles then the stream. Nothing is waited for when
// none is to come.
bool EEModTakeJoinPackage(std::string& outFiles, bool& outCame, std::string& outWhy);

#endif
