// DEVIATION: not in the original. The scenario editor's "put units at these places" action (EESEAPlaceUnitsAt >
// EEAction), a mod's (ee.ui.editor_place, ee/EEModUI.h): each unit at its point and facing on the ground, in one
// action, so that the editor's actions (the mods' editor_action, ee/EEModEvents.h) see the whole layout as one change.
// Its functions are in EESEARotateUnits.cpp, beside the rotate action it is made after. Requires ee/EEAction.h,
// <vector>.
#ifndef EE_EESEAPLACEUNITSAT_H
#define EE_EESEAPLACEUNITSAT_H

// one unit's place
struct EESEAPlaceUnitsAtEntry {
    unsigned long mUnitID;
    float mX;                               // the point on the map, its height the ground's
    float mY;
    float mYaw;
};

class EESEAPlaceUnitsAt : public EEAction {
public:
    EESEAPlaceUnitsAt(const std::vector<EESEAPlaceUnitsAtEntry>& inEntries);   // posts itself
    virtual void Virtual4();
    virtual void Virtual8() {}

    std::vector<EESEAPlaceUnitsAtEntry> mEntries;
};

#endif
