// Art of Conquest's functions of Empire Earth/Graphics Thread/EEE3DTracers.cpp (tools/game_switch.py): the tracer that
// aims at one of the target's attack points, places its impact effect and reports the hit
#include <windows.h>

#include "lle/LowLevelEngine.h"
#include "lle/GE2DPoint.h"
#include "lle/GE3DPoint.h"
#include "lle/GEVector.h"
#include "lle/GEColor.h"
#include "lle/GETextureCoordinate.h"
#include "lle/GE3DPlane.h"
#include "lle/GE3DLine.h"
#include "lle/GEOrientation.h"
#include "lle/GETransformation.h"
#include "lle/GETerrainMesh.h"
#include "lle/GESurface.h"
#include "lle/GETextureManager.h"
#include "lle/GETexture.h"
#include "lle/GEScreen.h"
#include "lle/GEViewport.h"
#include "lle/GEVertexArray.h"
#include "lle/GERasterizer.h"
#include "lle/GEMaterial.h"
#include "lle/GEModel.h"
#include "lle/SESoundManager.h"

#include "ee/EmpireEarth.h"
#include "ee/EEMap.h"
#include "ee/EEUnit.h"
#include "ee/EEPlayer.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EEPhysics.h"
#include "ee/RTSGraphics.h"
#include "ee/EEGraphics.h"
#include "ee/EEMedia.h"
#include "ee/EEGameSound.h"
#include "ee/EEGraphicEffect.h"
#include "ee/EEGraphicObject.h"
#include "ee/EERenderObject.h"
#include "ee/EEEffect.h"
#include "ee/EEEffect2D.h"
#include "ee/EEEffect3D.h"
#include "ee/EEEffectManager.h"
#include "ee/EEE3DTracers.h"

// FUNCTION: EXE 0x4fd373
// Creates a tracer shot from the shooter's weapon tag point (turret-aware) to a random point on the target, in the
// shooter's player colour, with its travel rate the effect's duration value over the path length
EEE3DTracers::EEE3DTracers(EEUnit* inFrom, EEUnit* inTo, EEGraphicEffect* inGraphicEffect, long inKind)
    : EEEffect3D(inTo, inGraphicEffect, inKind)
{
    GE3DPoint theStart;
    GE3DPoint theEnd;
    GE3DPoint theOffset;
    GETransformation theFromTransformation(inFrom->mComplexUnit->mPhysicalModel.GetLocation());
    GETransformation theToTransformation(inTo->mComplexUnit->mPhysicalModel.GetLocation());
    GEVector theDirection;
    EEModel* theModel = inFrom->GetModel();
    EEComplexUnit* theUnit = inFrom->mComplexUnit;
    EETagPointList* theList = inFrom->GetModel()->mTagPoints[theUnit->GetAnimation()];
    float theScale = inFrom->mComplexUnit->mPhysicalModel.GetScale();
    float theToScale = inTo->mComplexUnit->mPhysicalModel.GetScale();
    unsigned long theFrame = theUnit->mPhysicalModel.GetFrame();
    unsigned long theIndex = theUnit->mWeaponTagPoint;
    this->mPosition = 0.0f;
    this->mGraphicObject = NULL;
    this->mDrawPosition = 0.0f;
    if (theList != NULL && theList->GetNumTagPoints() != 0) {
        EETagPointList::Scale(theFromTransformation, theScale);
        if (theModel->GetNumParts() > 0) {
            GETransformation thePartTransformation(false);
            unsigned long theModelIndex;
            thePartTransformation.MakeIdentity();
            if (theModel->FindTurretPart(theList->GetTagPoint(theIndex)->mModel, theModelIndex) == 0)
                thePartTransformation.SetOrientationYPR(theUnit->mTurretAngles[theModelIndex], 0.0f, 0.0f);
            theList->GetTagPoint(theIndex)->GetPoint(theFrame, theFromTransformation, thePartTransformation, theStart);
        } else {
            theList->GetTagPoint(theIndex)->GetPoint(theFrame, theFromTransformation, theStart);
        }
        EETagPointList::Scale(theToTransformation, theToScale);
    } else {
        theFromTransformation.Apply(inFrom->GetModel()->mDefaultPoint, theStart);
    }
    theOffset = inTo->GetModel()->PickPoint();
    theToTransformation.Apply(theOffset, theEnd);
    theDirection.SetX(theEnd.GetX() - theStart.GetX());
    theDirection.SetY(theEnd.GetY() - theStart.GetY());
    theDirection.SetZ(theEnd.GetZ() - theStart.GetZ());
    this->mPath.SetStart(theStart);
    this->mPath.SetDirection(theDirection);
    theDirection.Normalize();
    float theYaw = UMArcTan2(-theDirection.GetX(), theDirection.GetY());
    float thePitch = UMArcCos(-theDirection.GetZ());
    thePitch -= 1.5707964f;
    GETransformation theTransformation(false);
    theTransformation.SetPosition(theStart.GetX(), theStart.GetY(), theStart.GetZ());
    theTransformation.SetOrientationYPR(theYaw, thePitch, 0.0f);
    theTransformation.SetElement(3, 0, 0.0f);
    theTransformation.SetElement(3, 1, 0.0f);
    theTransformation.SetElement(3, 2, 0.0f);
    theTransformation.SetElement(3, 3, 1.0f);
    this->SetTransformation(theTransformation);
    this->SetBoundingRadius(this->mGraphicEffect->GetSize());
    float theDuration = this->mGraphicEffect->mDuration * 0.00001f;
    this->mSpeed = theDuration / this->mPath.GetDirection().GetMagnitude();
    this->mColor = inFrom->mPlayer->mColor;
}
