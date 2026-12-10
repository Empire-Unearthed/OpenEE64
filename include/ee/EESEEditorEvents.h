// Actual editor UIEvent families. Nominal header placement provisional.
// All five are0c: original new sites19eec4 and19f439..19f489, RTTI/base chains.
#ifndef EE_EESEEDITOREVENTS_H
#define EE_EESEEDITOREVENTS_H
#include "lle/UIEvent.h"
#include <vector>
class EEUIEOpenCivBuilder : public UIEvent {
public:
    virtual ~EEUIEOpenCivBuilder() {}
    virtual long ProcessEvent(UIForm* inForm, UIEntity* inEntity); //19ef15
};
class EESEELoadScenario : public UIEvent {
public:
    virtual ~EESEELoadScenario() {}
    virtual long ProcessEvent(UIForm* inForm, UIEntity* inEntity); //1af59f
};
class EESEESaveScenario : public UIEvent {
public:
    virtual ~EESEESaveScenario() {}
    virtual long ProcessEvent(UIForm* inForm, UIEntity* inEntity); //1af74a
};
class EESEETestScenario : public UIEvent {
public:
    virtual ~EESEETestScenario() {}
    virtual long ProcessEvent(UIForm* inForm, UIEntity* inEntity); //1af77e
};
class EESEEExitScenario : public UIEvent {
public:
    virtual ~EESEEExitScenario() {}
    virtual long ProcessEvent(UIForm* inForm, UIEntity* inEntity); //1af7e2
};
// DEVIATION: ours. Two events of one trigger, one after the other: the event the control had (the game's, or an earlier
// mod's chain) first, then a mod's (EEUIFScenarioEditor::AddTriggerEvent). It holds a reference to each
class EESEEChain : public UIEvent {
public:
    EESEEChain(UIEvent* inFirst, UIEvent* inThen) : mFirst(inFirst), mThen(inThen) {}
    virtual ~EESEEChain();
    virtual long ProcessEvent(UIForm* inForm, UIEntity* inEntity);
protected:
    virtual long InitializeEvent();
    virtual long UninitializeEvent();
private:
    UIEvent* mFirst;                        // (referenced) NULL when the control had none
    UIEvent* mThen;                         // (referenced)
};

// DEVIATION: ours. One moment (down, held or up) of a key the mods bound on the editor: their events of it in the order
// bound (EEUIFScenarioEditor::AddModHotKey). Nothing runs while a control of the form has the keyboard
class EESEEModHotKey : public UIEvent {
public:
    virtual ~EESEEModHotKey();
    // inEvent run after the ones added before; the caller's reference is taken over
    void Add(UIEvent* inEvent);
    virtual long ProcessEvent(UIForm* inForm, UIEntity* inEntity);
protected:
    virtual long InitializeEvent();
    virtual long UninitializeEvent();
private:
    std::vector<UIEvent*> mEvents;          // (referenced)
};
#endif
