// Art of Conquest's functions of Empire Earth/Actions/EEACalamity.cpp (tools/game_switch.py): the Conquistadors' spell
// cast on its caster
#include <windows.h>
#include <vector>
#include <set>

#include "lle/LowLevelEngine.h"
#include "lle/GE2DPoint.h"
#include "lle/GERectangle.h"
#include "lle/NEMessage.h"
#include "lle/NESynchronousCommunications.h"

#include "ee/EmpireEarth.h"
#include "ee/EECommunications.h"
#include "ee/EEUserInterface.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EEPlayer.h"
#include "ee/EEUnit.h"
#include "ee/EEUnitPicker.h"
#include "ee/EECalamityClass.h"
#include "ee/EEMessage.h"
#include "ee/EEAction.h"
#include "ee/EEACalamity.h"

// FUNCTION: EXE 0x401ab2
// Builds the message that casts the selected calamity at a screen point (or at the caster for the Conquistador spell)
void EEACalamity::Cast(const GE2DPoint& inLocation)
{
    GETransformation theTransformation(::gWorld.mTransformation);
    GE3DPoint theWorldPoint;
    GE3DPoint thePoint;
    EEUnit* theUnit;
    long theX;
    long theY;
    if (this->mTechnology == kTechConquistadorsSpell) {
        theUnit = ::gWorld.GetUnit(this->mCasterID);
        if (theUnit) {
            theX = theUnit->mTileX;
            theY = theUnit->mTileY;
        } else {
            theX = this->mX;
            theY = this->mY;
        }
    } else {
        EETile* theFound;
        bool theOnUnit = EEPointUnitOrTileXY(inLocation, theFound, this->mX, this->mY, true);
        ::gWorld.ScreenToWorld(inLocation, theWorldPoint);
        theTransformation.Apply(theWorldPoint, thePoint);
        this->mTargetID = this->mCalamityClass->GetDefaultTarget(thePoint, this->mX, this->mY, theOnUnit);
        theUnit = ::gWorld.GetUnit(this->mTargetID);
        if (theUnit) {
            theX = theUnit->mTileX;
            theY = theUnit->mTileY;
        } else {
            theX = this->mX;
            theY = this->mY;
        }
    }
    this->mMessage = new EEMCastCalamity(this->mCasterID, this->mTargetID, theX, theY, this->mTechnology);
    if (this->mTechnology != kTechConquistadorsSpell)
        EEOrderAtCursor(inLocation, theUnit);
    gUserInterface->PostAction(this);
}
