// C:\EEX\Empire Earth\Calamities\EEAEMindControlFunctor.h (RECONSTRUCTION; file name inferred). The mind-control area
// effect's functor (vtable 0x43c5ec). EEAEMindControlFunctor.cpp is 0xac891..0xac991.
// Requires ee/EEContagionFunctor.h.
#ifndef EE_EEAEMINDCONTROLFUNCTOR_H
#define EE_EEAEMINDCONTROLFUNCTOR_H

class EEAEMindControlFunctor : public EEAreaEffectFunctor {   // vtable 0x43c5ec; sizeof 0x24
public:
    EEAEMindControlFunctor(EEGraphicEffect* inEffect, unsigned long inValue, long inMode);   // 0xac891
    virtual ~EEAEMindControlFunctor();      // +0x00 0xac8d6 (??_G 0xac8ba)
    virtual void Infect(EEUnit* inUnit, EECalamity* inCalamity);       // +0x28 0xac8e1
    virtual void Cure(EEUnit* inUnit, EECalamity* inCalamity);         // +0x2c 0xac918
    virtual void Apply(EEUnit* inUnit, float inElapsedTime, EECalamity* inCalamity);   // +0x30 0xac98e (empty)

    EEGraphicEffect* mEffect;               // +0x20
};

#endif
