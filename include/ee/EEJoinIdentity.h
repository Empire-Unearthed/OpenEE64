// EEJoinIdentity: the version text and join checksum the game presents to a host (new unit, not in the original
// game; Communications/EEJoinIdentity.cpp).
//
// The original's join check: a joining player sends its version text (gGameVersion) and its join checksum
// (gBinaryChecksum), and a host refuses one whose values are not its own, in the lobby
// (EELobbyGame::HandleJoinGameRequestHook) and again as the game connects (EEServer::ProcessConnectionRequest). The
// original's checksum was a byte sum over its DLLs, its tables, AI scripts and models and its archives' timestamps,
// and its version text ended in the checksum's low 13 bits (EEInitializeNetwork).
//
// Ours sums nothing: it presents a retail install's values, as constants. An identity is one install's checksum and
// the version text made from it as the original made it: the game's version from its "v" on (or a running simulation
// mod's GameVersion, ee/EEModManager.h), then "." and the checksum's low 13 bits in four digits. The game has a list
// of them, the one presented first first:
//   - Empire Earth: a NeoEE install's, 336547494 ("v2.00.3750": its patched Low-Level Engine.dll and TCP
//     Protocol.dll and NeoEE's four tables in Data\Db), then the Empire Earth Community's install without them
//     (EE_Setup.exe, empireearth.eu), 244944266 ("v2.00.3466"), then the GOG and Steam releases', 244943774
//     ("v2.00.2974"). EE_Setup.exe's and GOG's differ only in their Low-Level Engine.dll (the community's is
//     patched), which this program does not run.
//   - A running simulation mod that plays as another game states that game's list (mod.ini's JoinChecksums: Art of
//     Conquest's, a NeoEE install's 504356262 ("v1.00.7590"), then EE_Setup.exe's 237718113, then GOG's and Steam's
//     237717621); where two do, the later in the load order's.
//
// Joining: a join presents the first identity (EEJoinIdentityPresentFirst). A retail host that refuses it for its
// version or checksum is asked again with the next (EEJoinIdentityPresentNext; StagingLogic::JoinGame), until one is
// taken or none is left. The identity a join was taken with stays presented, and the game's connection to the host
// presents it again.
// Hosting: a player presenting any identity of the list is taken (EEJoinIdentityMatch), so the retail players of
// every install of the game join, and ours whichever identity they present.
//
// What the identity does not check is the data: a player whose tables differ from the host's is taken and the game
// desyncs, as two retail installs with the same DLLs and edited tables do. Our players' simulation mods are checked
// apart, on a channel a retail game does not read (ee/EEModJoin.h).
#ifndef EE_EEJOINIDENTITY_H
#define EE_EEJOINIDENTITY_H

#include <string>

// The identities taken from the game's version and the running simulation mods, the first presented
// (EEInitializeNetwork: after the mods have started, which may state the version and the list)
void EEJoinIdentityStart();
// The first identity presented again (a join begins)
void EEJoinIdentityPresentFirst();
// The next identity presented -> false when the one presented is the last (it stays presented)
bool EEJoinIdentityPresentNext();

// How a joining player's version text and checksum compare with the identities
enum EEJoinMatch {
    kJoinMatches,           // they are one of the identities
    kJoinOtherVersion,      // no identity has that version text (the original's wrong version)
    kJoinOtherChecksum      // an identity has that version text, none with that checksum (the original's other files)
};
EEJoinMatch EEJoinIdentityMatch(const char* inVersion, unsigned long inChecksum);

// The identities' version texts, in the order they are presented ("v2.00.3466, v2.00.2974")
std::string EEJoinIdentityVersions();

#endif
