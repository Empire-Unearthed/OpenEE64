// EEUCAirplane.h (RECONSTRUCTION from RTTI/vtables/ctors; one header per class; provisional names). Classes:
// EEUCAirplane.
// Names, argument/return types and member types inferred (signatures from `ret N` and the bodies, ctor
// arguments from their stores, members from layout.py); PLACEHOLDER members cover objects not decoded yet.
// Requires the engine declarations of: -.
#ifndef EE_EEUCAIRPLANE_H
#define EE_EEUCAIRPLANE_H

// Art of Conquest: its own header (src/Art of Conquest/include/ee/EEUCAirplane.h)

#include "ee/EEUnit.h"

class EEComplexUnit;
class EEUnit;
class EEUnitClass;

// Empire Earth.exe: bases EEUCAirplane > EEUnitClass > UReferenceCounter; 55 slots; ctor inline
class EEUCAirplane : public EEUnitClass {
public:
    EEUCAirplane();                         // inline
    EEUCAirplane(EEUnitClassRecord* inRecord);   // inline: defined in EEUnitClass.cpp (the class factory)
    EEUCAirplane(EEUnitClassRecord* inRecord, EEPhysicsModel* inModel);   // inline: defined in EEUnitClass.cpp (the class factory)
    virtual ~EEUCAirplane() {}              // +0x00
    virtual bool CanAttackMove();           // +0x10 0xb129c trivial: mov al, 1; ret (ICF)
    virtual float GetHeightAt(EEComplexUnit* inUnit, const GE3DPoint& inLocation); // +0x24 0x1fb3b7
    virtual void GetSoundParameters(EEUnit* inUnit, EESoundObject* inSound, float* outVolume, float* outPan, float* outPitch);  // +0x2c 0x1fb688
    virtual void ActionChanged(EEComplexUnit* inUnit); // +0x74 0x1fbba0
    virtual void UnitCreated(EEComplexUnit* inUnit);  // +0x78 0x1fc706
    virtual void AddToTile(EEUnit* inUnit);   // +0x84 0x20652c (ICF: EEUCAirAnimal, EEUCHelicopter...)
    virtual bool HasArrived(EEComplexUnit* inUnit, float inValue);  // +0x88 0x1fd338
    virtual void RemoveFromTile(EEUnit*);  // +0x94 0x20665b (ICF: EEUCAirAnimal, EEUCHelicopter...)
    virtual long EvaluateCondition(EEComplexUnit* inUnit, unsigned long inEvent);  // +0x9c 0x1fe2d8
    virtual void Update(EEComplexUnit* inUnit);      // +0xb4 0x1fe6aa
    virtual long Animate(EEComplexUnit*);   // +0xbc 0x2052fb trivial: push dword ptr [esp + 4]; call; ret 4 (ICF: EEUCAirAnimal, EEUCHelicopter...)
    // non-virtual members (EEUCAirAnimal::ReturnToAirport / Update call them) (provisional names)
    void FlyToGoal(GE3DPoint& inPoint, EEComplexUnit* inUnit);  // 0x1fb8e7
    unsigned long GetNextFlightState(EEComplexUnit* inUnit);  // 0x1fd12f (the unit's next flight state: EEComplexUnit::mCurrentPhysicsOrder)
    bool ReturnToAirport(EEComplexUnit* inUnit);  // 0x1fa38d (ICF: EEUCAirAnimal::ReturnToAirport, the same body)
    void GetGroundHeight(GE3DPoint& inPoint, float* outHeight);  // 0x1fbac2
    long GetNextFlightPoint(EEComplexUnit* inUnit, GE3DPoint& outTarget, float* outClimb);  // 0x1fbb59 (GetNextWaypointPoint's result)
    bool IsBombOnTarget(EEComplexUnit* inUnit);  // 0x1fc749 (a bomb dropped now reaches the target)
    void ApproachCarrier(EEComplexUnit* inUnit, bool inSteep);  // 0x1fcaa8 (the carrier approach)
    void TakeOffFromCarrier(EEComplexUnit* inUnit);  // 0x1fcec6 (the carrier take-off)
    void ApproachRunway(EEComplexUnit* inUnit, long inDX, long inDY);  // the runway approach (expanded in the four below)
    void ApproachRunwayPosX(EEComplexUnit* inUnit);  // 0x1fd3d6
    void ApproachRunwayPosY(EEComplexUnit* inUnit);  // 0x1fd69d
    void ApproachRunwayNegY(EEComplexUnit* inUnit);  // 0x1fd966
    void ApproachRunwayNegX(EEComplexUnit* inUnit);  // 0x1fdc2e
    void TakeOffFromRunway(EEComplexUnit* inUnit, long inDX, long inDY);  // the take-off run (expanded in the four below)
    void TakeOffFromRunwayPosX(EEComplexUnit* inUnit);  // 0x1fdef6
    void TakeOffFromRunwayPosY(EEComplexUnit* inUnit);  // 0x1fdfb4
    void TakeOffFromRunwayNegY(EEComplexUnit* inUnit);  // 0x1fe072
    void TakeOffFromRunwayNegX(EEComplexUnit* inUnit);  // 0x1fe130
    bool IsAwayFromGoal(EEComplexUnit* inUnit);  // 0x1fe1ee (away from the carrier's deck point)
    // members OPEN: a base's sizeof is unknown (no new site), so this class's own members cannot be placed yet
};

// cdecl helpers of the flying classes (provisional names; types inferred)
void EEGetTilesNearPoint(const GE3DPoint& inPoint, float inDistance, std::vector<EETileCoordinate>& outTiles);  // 0x24b212 (EEMap.cpp's range)
// 0x24939d: EEFindDropLocation (ee/EEUnit.h)
double EEGetHitDistanceSquared(EEComplexUnit* inUnit, EEUnit* inTarget, float inArg3, float inArg4);  // 0x2494cb
// DEVIATION (AoC as a mod): Art of Conquest's function, declared in both games (the base game has no body): a carrier's
// aircraft made for a unit (its landable's unit, 0x20b6ff)
void EECreateCarrierAircraft(EEComplexUnit* inUnit, long inPlayer);
EEComplexUnit* EEConvertUnit(EEComplexUnit* inUnit, long inPlayer, bool inIsConversion);  // 0x24e7da (the unit itself, passed on to EEMakeUnitCopy/EEAddDeadUnitStatistic)

#endif
