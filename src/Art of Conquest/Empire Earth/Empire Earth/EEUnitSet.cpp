// Art of Conquest's functions of Empire Earth/Empire Earth/EEUnitSet.cpp (tools/game_switch.py): The unit set as Art
// of Conquest has it: an included set
#include <windows.h>
#include <set>
#include <vector>

#include "lle/LowLevelEngine.h"

#include "ee/EEUnit.h"
#include "ee/EEUnitSetManager.h"

// NEAR: branch layout/register use of the include/exclude tests (the original keeps both find results in bl/al
// and threads the mB38 test); behaviour is the reading above
// FUNCTION: EXE 0x536ea5
// Returns whether a unit type is in the set: in a family and not listed (family sets) or listed, or in the
// included set; never when in the excluded set (an empty set allows every type)
bool EEUnitSet::Contains(unsigned long inUnitType)
{
    bool theAllowed = false;
    if (this->mFamilies.size() == 0 && this->mUnitTypes.size() == 0 && this->mIncludedSet == NULL) {
        theAllowed = true;
    } else {
        EEUnitClass* theClass = gUnitClassTable[inUnitType];
        if (theClass != NULL) {
            bool theInIncluded = this->mFamilies.find(theClass->mFamily) != this->mFamilies.end();
            bool theInExcluded = this->mUnitTypes.find(inUnitType) != this->mUnitTypes.end();
            if (this->mHasFamilies)
                theAllowed = theInIncluded && !theInExcluded;
            else
                theAllowed = theInExcluded;
        }
        if (!theAllowed && this->mIncludedSet != NULL && this->mIncludedSet->Contains(inUnitType))
            theAllowed = true;
    }
    if (theAllowed) {
        if (this->mExcludedSet != NULL && this->mExcludedSet->Contains(inUnitType))
            return false;
        return true;
    }
    return false;
}
