// Art of Conquest's texts of the unload goal that ask whether the transport is an airplane, for its mod's native
// module (new unit, not in the original game): EEUGUnloadTransport::CanUnloadAtDestination, FindUnloadTiles and
// Unload, the whole of its Units/EEUGUnloadTransport.cpp, compiled in the airplane family's view
// (../EEAoCAirplaneHeaders.h) so that the airplane they cast to is the module's. The three are marked functions of
// the game: defined here, they override the game's texts (ee/EEModOverride.h), and the module's build takes no other
// text of them.
#include "EEAoCAirplaneHeaders.h"
#include "../../Empire Earth/Units/EEUGUnloadTransport.cpp"
