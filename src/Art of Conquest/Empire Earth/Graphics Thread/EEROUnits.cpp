// Art of Conquest's functions of Empire Earth/Graphics Thread/EEROUnits.cpp (tools/game_switch.py): The unit render
// object as Art of Conquest has it: sub models take the texture's frames, and the robotic farm stays opaque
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
#include "lle/GEPolygonArray.h"
#include "lle/GERasterizer.h"
#include "lle/GERhombus.h"
#include "lle/GELine.h"
#include "lle/GEMaterial.h"
#include "lle/GEModel.h"
#include "lle/GEModelManager.h"
#include "lle/GEText.h"
#include "lle/UIControl.h"
#include "lle/UIEvent.h"
#include "lle/UIForm.h"
#include "lle/UIManager.h"
#include "lle/UILayoutUtility.h"
#include "lle/UIAnchor.h"
#include "GEWindow.h"

#include "ee/EmpireEarth.h"
#include "ee/EEMap.h"
#include "ee/EEUnit.h"
#include "ee/EEPlayer.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/RTSGraphics.h"
#include "ee/EEGraphics.h"
#include "ee/EEGraphicObject.h"
#include "ee/EERenderObject.h"
#include "ee/EEEffect.h"
#include "ee/EERenderLists.h"
#include "ee/EEUIManager.h"
#include "ee/EEUIFMainGame.h"
#include "ee/EEUIFScenarioEditor.h"
#include "ee/EEROUnits.h"
#include "ee/EEModCivilizations.h"
#include "ee/EEModData.h"   // DEVIATION (AoC as a mod): EE_DATA, for the variables a native mod reads

// the unit's named consts the function here uses (provisional names)
const float kMinAlphaRef = 0.03f;           // 0x441ba4
const float kZWriteOpacity = 0.6f;          // 0x441ba8

extern bool& gShowCollisionSpheres;          // 0x5318dc (the units' collision spheres are drawn; provisional name)
extern EE_DATA bool& gInCinematic;                   // 0x5318e0 (no rings, bars or labels; provisional name)
extern EE_DATA bool& gInterpolateFrames;     // 0x5308cf (the frames are interpolated; provisional name)
extern EE_DATA long& gModelDetail;           // 0x530898 (0: full opacity, 1: half, else opaque; provisional name)
extern bool gUnitPanelActive;               // 0x5297a0 (EEROUserInterface.cpp)
extern GEFont* gU531994;                    // 0x531994 (the labels' default font; before gFontTahoma10; provisional name)
extern EERenderUnit* gU529044;              // 0x529044 (the unit with the debug label; EERenderObject.cpp; provisional name)
extern UWideString gU529030;                // 0x529030 (that label; EERenderObject.cpp; provisional name)

// FUNCTION: EXE 0x515cc7
// Draws a unit's model: frame textures, player colour, turret/orbital/wheel rotations, frames and opacity
// (model detail), then its second graphic object's model (a robotic farm's at full opacity when gone or at 1 hp)
void EEROUnits::DrawUnitModel(EERenderUnit* inUnit)
{
    GETransformation theRotation;
    GETransformation theTransformation;
    GEModel* theModel = inUnit->mSource->mModels[inUnit->mAnimation];
    GETexture* theTexture = inUnit->mSource->mTextures[inUnit->mAnimation];
    unsigned long theScreen = gScreenIndex;
    unsigned long theYawCount = inUnit->mTurretAngles.size();
    unsigned long theRollCount = inUnit->mOrbitalAngles.size();
    unsigned long thePitchCount = inUnit->mWheelAngles.size();
    unsigned long i;
    if (!inUnit->mSource->mIsDrawn || !(inUnit->mScale > 0.0f))
        return;
    if (inUnit->mSource->mAlphaReference <= inUnit->mOpacity)
        gRasterizer->SetAlphaTestingRefValue(inUnit->mSource->mAlphaReference, gScreenIndex);
    else
        gRasterizer->SetAlphaTestingRefValue(kMinAlphaRef, gScreenIndex);
    gRasterizer->SetZBuffer(inUnit->mOpacity <= kZWriteOpacity ? 2 : 3, theScreen);
    inUnit->mSource->SetGroupColor(inUnit->mPlayerColor, inUnit->mAnimation);
    theModel->SetOpacity(inUnit->mOpacity);
    // DEVIATION (texture layers): the texture the mods give the player's unit of its class in its age (a layer laid
    // on the graphic's, its skin coloured; another texture), else the graphic's (ee/EEModCivilizations.h)
    theTexture = EEModUnitTexture(inUnit->mSource, (unsigned long)inUnit->mAnimation, inUnit->mPlayerID,
                                  (long)inUnit->mUnitClassIndex, theTexture);
    theModel->SetTexture(theTexture, theScreen);
    for (unsigned long theMaterial = 1; theMaterial < theModel->GetMaterialCount(); theMaterial++) {
        if (theTexture == NULL)
            continue;
        GEMaterial* theFirst = theModel->GetMaterial(theMaterial);
        theFirst->SetTexture(theFirst->GetTextureIndex() < theTexture->GetFrameCount() ? theTexture->GetFrameTexture(theFirst->GetTextureIndex()) : theTexture->GetFrameTexture(0), theScreen);   // past the frame count, frame 0 (0x115e53 jae)
        for (unsigned long theSub = 0; theSub < theModel->GetSubModelCount(); theSub++) {
            GEModel* theSubModel = theModel->GetSubModel(theSub);
            for (unsigned long j = 0; j < theSubModel->GetMaterialCount(); j++) {
                GEMaterial* theOther = theSubModel->GetMaterial(j);
                if (theOther->GetTextureIndex() < theTexture->GetFrameCount())
                    theOther->SetTexture(theTexture->GetFrameTexture(theOther->GetTextureIndex()), theScreen);
            }
        }
    }
    for (i = 0; i < theYawCount; i++) {
        theRotation.SetOrientationYPR(inUnit->mTurretAngles[i], 0.0f, 0.0f);
        inUnit->mTurretModels[i]->SetGraphicsPreModelTransform(theRotation);
    }
    for (i = 0; i < theRollCount; i++) {
        theRotation.SetOrientationYPR(inUnit->mOrbitalAngles[i], 0.0f, 0.0f);
        inUnit->mOrbitalModels[i]->SetGraphicsPreModelTransform(theRotation);
    }
    for (i = 0; i < thePitchCount; i++) {
        theRotation.SetOrientationYPR(0.0f, inUnit->mWheelAngles[i], 0.0f);
        inUnit->mWheelModels[i]->SetGraphicsPreModelTransform(theRotation);
    }
    if (inUnit->mHasSubModelOffset) {
        GEModel* theSubModel = theModel->GetSubModel(0);
        theTransformation = theSubModel->GetGraphicsPostModelTransform();
        theTransformation.SetPosition(theSubModel->GetInternalTransform(0).GetX() * inUnit->mSubModelOffsetScale * -1.0f,
                                      theSubModel->GetInternalTransform(0).GetY() * inUnit->mSubModelOffsetScale * -1.0f,
                                      theSubModel->GetInternalTransform(0).GetZ() * inUnit->mSubModelOffsetScale * -1.0f);
        theSubModel->SetGraphicsPostModelTransform(theTransformation);
    }
    theModel->SetGraphicsCurrentFrame(inUnit->mCurrentFrame);
    theModel->SetGraphicsNextFrame(inUnit->mNextFrame);
    theModel->SetGraphicsScale(inUnit->mScale);
    theModel->SetGraphicsPostModelTransform(inUnit->mTransformation);
    theModel->SetFractionalFramePosition(gInterpolateFrames ? inUnit->mFraction : 0.0f);
    theModel->PrepareTransforms();
    if (inUnit->mUnitClassIndex == kUnitTypeWaypoint)
        theModel->GetMaterial(0)->SetColor(inUnit->mTintColor);
    if (gModelDetail == 0)
        gRasterizer->Draw(theModel, theScreen, inUnit->mSource->mOpacity, gOrthographicView);
    else if (gModelDetail == 1)
        gRasterizer->Draw(theModel, theScreen, inUnit->mSource->mOpacity * 0.5f, gOrthographicView);
    else
        gRasterizer->Draw(theModel, theScreen, 1.0f, gOrthographicView);
    if (inUnit->mSource2 == NULL || !inUnit->mSource2->mIsDrawn)
        return;
    theModel = inUnit->mSource2->mModel;
    if (theModel == NULL)
        return;
    theModel->GetMaterial(0)->SetTexture(inUnit->mSource2->mTexture, theScreen);
    inUnit->mSource2->SetGroupColor(inUnit->mPlayerColor, 0);
    theTransformation.SetPosition(inUnit->mTransformation.GetX(), inUnit->mTransformation.GetY(),
                                  inUnit->mTransformation.GetZ());
    theModel->SetGraphicsPostModelTransform(theTransformation);
    theModel->SetGraphicsScale(inUnit->mScale);
    theModel->PrepareTransforms();
    EEUnit* theUnit;
    if (inUnit->mUnitClassIndex == kUnitTypeRoboticFarm &&
        ((theUnit = static_cast<EEUnit*>(gWorld.GetUnit(inUnit->mUnitId))) == NULL || theUnit->mHitPoints == 1))
        theModel->SetOpacity(1.0f);
    else
        theModel->SetOpacity(inUnit->mOpacity);
    gRasterizer->Draw(theModel, theScreen, inUnit->mSource->mOpacity, gOrthographicView);
}
