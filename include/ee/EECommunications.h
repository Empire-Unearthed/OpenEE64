// The game's network endpoint (RECONSTRUCTION; file name inferred; provisional global name): an EEClient or
// EEServer (both NESynchronousCommunications) at 0x5319c8. Requires lle/NESynchronousCommunications.h.
#ifndef EE_EECOMMUNICATIONS_H
#define EE_EECOMMUNICATIONS_H
#include "ee/EEModData.h"   // DEVIATION (AoC as a mod): EE_DATA, for the variables a native mod reads

extern EE_DATA NESynchronousCommunications* gCommunications;   // 0x5319c8

#endif
