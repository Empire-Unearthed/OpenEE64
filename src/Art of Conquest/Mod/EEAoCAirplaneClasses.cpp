// EEAoCAirplaneClasses: Art of Conquest's airplane family registered where the game makes a unit class by its
// record's category (new unit, not in the original game; ee/EEClassRegistry.h, gUnitCategoryClasses): its airplane
// (category 3), its flying animal (28) and its planet spaceship (34), as its class factory makes them (EXE 0x6358b1).
// The classes are Art of Conquest's texts, compiled whole from where they are (Classes/EEUCLandable.cpp,
// EEUCAirplane.cpp, EEUCAirAnimal.cpp, EEUCPlanetSpaceship.cpp), under the module's own names
// (EEAoCAirplaneHeaders.h says why). With the mod running every unit class of the three categories is the module's:
// the game's EEUCAirplane and EEUCAirAnimal are made by the factory's switch only for a category nothing registered,
// and no text of the game outside their own units names them.
#include <windows.h>
#include <vector>

#include "EEAoCAirplaneHeaders.h"

#include "lle/LowLevelEngine.h"
#include "lle/U2DPoint.h"
#include "lle/GEViewport.h"
#include "lle/GEPhysicalModel.h"
#include "lle/FSRestorable.h"
#include "lle/USingleton.h"

#include "ee/EEUnit.h"
#include "ee/EEPhysicsModel.h"
#include "ee/EEUnitClassIDs.h"
#include "ee/EEUCLandable.h"
#include "ee/EEUCAirplane.h"
#include "ee/EEUCAirAnimal.h"
#include "ee/EEUCPlanetSpaceship.h"
#include "ee/EEAoCAirplaneCtors.h"
#include "ee/EEModNative.h"

#include "EEAoCMod.h"

static EEUnitClass* EEMakeAirplane(EEUnitClassRecord* inRecord)
{
    return new EEUCAirplane(inRecord);
}

static EEUnitClass* EEMakeAirAnimal(EEUnitClassRecord* inRecord)
{
    return new EEUCAirAnimal(inRecord);
}

static EEUnitClass* EEMakePlanetSpaceship(EEUnitClassRecord* inRecord)
{
    return new EEUCPlanetSpaceship(inRecord);
}

// The airplane family's classes registered for inMod (EEModMain: EEAoCMod.cpp)
void EEAoCRegisterAirplaneClasses(const EEModHost* inHost, const EEMod& inMod)
{
    EEModRegisterClass(inHost, inMod, gUnitCategoryClasses, kUnitCategoryAirplane, &EEMakeAirplane);
    EEModRegisterClass(inHost, inMod, gUnitCategoryClasses, kUnitCategoryAirAnimal, &EEMakeAirAnimal);
    EEModRegisterClass(inHost, inMod, gUnitCategoryClasses, kUnitCategoryPlanetSpaceship, &EEMakePlanetSpaceship);
}
