// EEAoCMod: the Art of Conquest mod's native module, what its units share (new, not in the original game;
// EEAoCMod.cpp).
#ifndef EE_EEAOCMOD_H
#define EE_EEAOCMOD_H

class EEMod;
struct EEModHost;

// The civilization powers' handlers of the game's hooks registered for inMod (EEAoCCivPowers.cpp)
void EEAoCRegisterCivPowers(const EEModHost* inHost, const EEMod& inMod);
// The civilization powers' category of upgrades added for inMod (EEAoCCivilization.cpp)
void EEAoCRegisterPowersCategory(const EEModHost* inHost, const EEMod& inMod);
// Art of Conquest's own classes registered for inMod, each where the game makes its kind (EEAoCClasses.cpp)
void EEAoCRegisterClasses(const EEModHost* inHost, const EEMod& inMod);
// Art of Conquest's airplane family registered for inMod: its airplane, flying animal and planet spaceship, the
// module's own classes in place of the game's of those categories (EEAoCAirplaneClasses.cpp)
void EEAoCRegisterAirplaneClasses(const EEModHost* inHost, const EEMod& inMod);

// Art of Conquest's option of the scenario editor's game page, Use Carbon Resource, registered for inMod: its
// handlers of the page's four hooks (EEAoCEditor.cpp)
void EEAoCRegisterEditor(const EEModHost* inHost, const EEMod& inMod);

// Art of Conquest's save layout registered for inMod, when the module's build brought the functions that read and
// write it (EEAoCSaveLayout.cpp) -> false, with nothing registered, when the game refuses the layout (logged)
bool EEAoCRegisterSaveLayout(const EEModHost* inHost, const EEMod& inMod);

#endif
