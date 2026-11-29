// EEAoCAirplaneHeaders: the view of the module's units that compile Art of Conquest's airplane family (new header,
// not in the original game). Art of Conquest's airplane is another class than the game's of that name: a landable
// stands between it and EEUnitClass, with slots of its own, and its header, ee/EEUCAirplane.h, replaces the game's
// whole. The module brings that family as its own classes and registers them for their categories
// (EEAoCAirplaneClasses.cpp), so that with the mod running no unit class of those categories is the game's.
//
// In these units, and only in them, ee/EEUCAirplane.h is Art of Conquest's, and its classes of the game's names
// take names of the module's own: EEUCAirplane is EEAoCAirplane and EEUCAirAnimal is EEAoCAirAnimal, here. Two
// classes of one name and two layouts, one in the exe and one in the module, would have one run-time type name: a
// cast to the class would take either for the other. Under their own names the module's classes are no kin of the
// game's, and a text that asks for an airplane (a cast in the unload goal, Classes/EEUGUnloadTransport.cpp) asks for
// the module's because it is compiled here. Every other header of the game is the exe's, as in the module's other
// units (EEAoCHeaders.h).
#ifndef EE_EEAOCAIRPLANEHEADERS_H
#define EE_EEAOCAIRPLANEHEADERS_H

#include "EEAoCHeaders.h"

#define EEUCAirplane EEAoCAirplane
#define EEUCAirAnimal EEAoCAirAnimal

#pragma include_alias("ee/EEUCAirplane.h", "../include/ee/EEUCAirplane.h")
#pragma include_alias("ee/EEUCLandable.h", "../include/ee/EEUCLandable.h")
#pragma include_alias("ee/EEUCPlanetSpaceship.h", "../include/ee/EEUCPlanetSpaceship.h")

#endif
