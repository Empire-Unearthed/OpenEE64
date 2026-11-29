// EEPMSpaceship.h (RECONSTRUCTION; file name inferred). The spaceship's physics model (RTTI EEPMSpaceship), an empty
// singleton like the other EEPM* classes: gPhysicsModels[11]. Its code is Physics Thread/EEPMSpaceship.cpp, range
// 0x15dd66..0x15f49d.
// Requires ee/EEPhysicsModel.h.
#ifndef EE_EEPMSPACESHIP_H
#define EE_EEPMSPACESHIP_H

class EEPMSpaceship : public EEPhysicsModel {
public:
    virtual void Step0(EEComplexUnit* inUnit);       // +0x04 0x15dd66
    virtual void ApplyBob(EEComplexUnit* inUnit) {}    // +0x08 (empty: 0x157269)
    virtual void Move(EEComplexUnit* inUnit);        // +0x0c 0x15e2db
    virtual void Step1(EEComplexUnit* inUnit);       // +0x10 0x15e047
    virtual void TurnToward(EEComplexUnit* inUnit, const GE3DPoint& inFrom, const GE3DPoint& inTo, float* outA, float* outB, float* outC, bool inUseFacingOffset);  // +0x1c 0x15e718
    virtual long PitchMode(EEComplexUnit* inUnit, float inRate, float inAngle);  // +0x2c 0x15c146
    virtual void Step2(EEComplexUnit* inUnit) {}       // +0x34 (empty: 0x157269)
    virtual void Collide(EEComplexUnit* inUnit);     // +0x3c 0x15e754
    virtual bool PushMoving(EEComplexUnit* inUnit, EEComplexUnit* inOther);  // +0x44 0x15e760
    virtual void RemoveBob(EEComplexUnit* inUnit);   // +0x48 0x15ee8a
    virtual void AfterStep(EEComplexUnit* inUnit);   // +0x4c 0x15be0e
    virtual void Step4(EEComplexUnit* inUnit);       // +0x50 0x15ef1a
    virtual void Step5(EEComplexUnit* inUnit);       // +0x54 0x15f0fe
    virtual bool ClipStep(EEComplexUnit* inUnit, const GEVector& inMove, GE3DPoint& ioLocation, float* outDistance);    // +0x58 0x15f21d
};

#endif
