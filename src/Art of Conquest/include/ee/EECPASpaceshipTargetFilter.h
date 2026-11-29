// The spaceship sub group's target predicate: operator() 0x457de and Accept 0x457fd. Sixteen-byte record, nominal
// spelling and original header placement provisional.
#ifndef EE_EECPASPACESHIPTARGETFILTER_H
#define EE_EECPASPACESHIPTARGETFILTER_H
class EECPASGSpaceship;
class EEPlayer;
class EEComplexUnit;

class EECPASpaceshipTargetFilter {
public:
    EECPASGSpaceship* mGroup;
    EEPlayer* mPlayer;
    long mPlayerID;
    bool mIncludeEnemies;
    bool mAllowShore;
    bool operator()(EEComplexUnit* inUnit);
    bool Accept(EEComplexUnit* inUnit);
};
#endif
