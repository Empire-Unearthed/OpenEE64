// C:\EEX\Empire Earth\...\EEALasso.h (RECONSTRUCTION; file path inferred). The lasso (rubber band)
// selection action (RTTI EEALasso > EEAction; vtable 0x438c74, sizeof 0x10; ctor inline, dtor 0x289f out of line):
// holds its EEMSelectUnits message (+0x0c, referenced). Requires ee/EEAction.h, ee/EEMessage.h.
#ifndef EE_EEALASSO_H
#define EE_EEALASSO_H

class EEALasso : public EEAction {
public:
    EEALasso() { this->mMessage = NULL; }
    virtual ~EEALasso();
    virtual void Virtual4();                // +0x04 (0x28c4)
    virtual void Virtual8();                // +0x08 (the shared empty slot 0x1720c6)
    virtual void SelectInRectangle(const GERectangle& inRectangle, long inArg2) {}  // +0x0c (0xac9c8 `ret 8`)
    // 0x28e5 (EEALasso.cpp; called from 0x1973e8): builds the selection message for a lasso over inRectangle (inFlags
    // 2: add and remove, 1: add; unit type 0xdf: select the patrol group inPatrolGroup) and posts the action
    void SelectUnits(const GERectangle& inRectangle, long inFlags, unsigned long inUnitType, long inPatrolGroup);

    EEMSelectUnits* mMessage;               // +0x0c
    // DEVIATION: ours. The messages that carry the box's units beyond the first message's 63, in the order they are
    // sent after it (EEMSelectUnits::CreateContinuation)
    std::vector<EEMSelectUnits*> mContinuations;
};

#endif
