// Art of Conquest's functions of Empire Earth/Graphics Thread/EEEffect.cpp (tools/game_switch.py): The effects' common
// code as Art of Conquest has it: the ground quad and strip of the energy wave and wall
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

#include "ee/EmpireEarth.h"
#include "ee/EEMap.h"
#include "ee/RTSRegionTable.h"
#include "ee/EEUnit.h"
#include "ee/EEPlayer.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EEPhysics.h"
#include "ee/RTSGraphics.h"
#include "ee/EEGraphics.h"
#include "ee/EEMedia.h"
#include "ee/EEGraphicEffect.h"
#include "ee/EEGraphicObject.h"
#include "ee/EERenderObject.h"
#include "ee/EEEffect.h"
#include "ee/EEEffect2D.h"
#include "lle/URandom.h"
#include "lle/GEModelManager.h"
#include "lle/GEPolygonArray.h"
#include "lle/GEQuaternion.h"
#include "ee/EEWorld.h"
#include "ee/EEModData.h"   // DEVIATION (AoC as a mod): EE_DATA, for the variables a native mod reads

// the effects' random numbers (defined in the base unit)
extern EE_DATA URandom sEffectRandom;

// The quad batch of the flat/heightened ground quads (one draw call per 0x800 vertices; defined in the base unit)
struct EEEffectBatch {
    GEVertexArray* mVertices;               // +0x00
    GETexture* mTexture;                    // +0x04 (referenced twice by BeginEffectBatches)
    float mAlphaReference;                  // +0x08 (the smallest reference value of the batch; 1 when empty)
    unsigned long mCount;                   // +0x0c vertices
};
extern EE_DATA EEEffectBatch sEffectGroundBatch;  // 0x4e8da8
void FlushEffectGroundBatch();

// FUNCTION: EXE 0x502f57
// Returns a random long from the minimum to the maximum (clamped to the maximum) (provisional name)
long GetEffectRandomLong(long inMinimum, long inMaximum)
{
    long theResult = UMFloatToLong(sEffectRandom.Generate() * (inMaximum - inMinimum) + inMinimum);
    if (theResult > inMaximum)
        theResult = inMaximum;
    return theResult;
}

// FUNCTION: EXE 0x503634
// Adds a flat ground quad turned by the yaw to the ground batch with a separate opacity per corner, drawing the
// batch first when it is full
void AddGroundQuad(const GE3DPoint& inCenter, const GEColor& inColor, float inYaw, float inSize, float* inHeights,
              float inBrightness, float inAlphaReference)
{
    GE3DPoint theCorner;
    GE3DPoint thePoint;
    GEVector theUp(0.0f, 0.0f, 1.0f);
    GEVector theNormal;
    GETransformation theTransformation(false);
    unsigned long theIndex = sEffectGroundBatch.mCount;
    GEColor theColor(inColor.GetRed() * inBrightness, inColor.GetGreen() * inBrightness, inColor.GetBlue() * inBrightness);
    float theHalfSize = inSize * 0.5f;
    if (theIndex == 0x800) {
        FlushEffectGroundBatch();
        theIndex = 0;
    }
    if (inAlphaReference < sEffectGroundBatch.mAlphaReference)
        sEffectGroundBatch.mAlphaReference = inAlphaReference;
    theTransformation.SetOrientationYPR(inYaw, 0.0f, 0.0f);
    theTransformation.SetPosition(inCenter);
    theTransformation.SetElement(3, 0, 0.0f);
    theTransformation.SetElement(3, 1, 0.0f);
    theTransformation.SetElement(3, 2, 0.0f);
    theTransformation.SetElement(3, 3, 1.0f);
    theTransformation.Apply(theUp, theNormal);
    float theNegativeHalfSize = -theHalfSize;
    theCorner.SetX(theNegativeHalfSize);
    theCorner.SetY(theHalfSize);
    theTransformation.Apply(theCorner, thePoint);
    GETextureCoordinate theCoordinate(0.0f, 0.0f);
    sEffectGroundBatch.mVertices->SetVertex(theColor, thePoint, theNormal, theCoordinate, inHeights[0], theIndex);
    theCorner.SetX(theHalfSize);
    theCorner.SetY(theHalfSize);
    theIndex++;
    theTransformation.Apply(theCorner, thePoint);
    theCoordinate.SetU(1.0f);
    theCoordinate.SetV(0.0f);
    sEffectGroundBatch.mVertices->SetVertex(theColor, thePoint, theNormal, theCoordinate, inHeights[1], theIndex);
    theCorner.SetX(theHalfSize);
    theCorner.SetY(theNegativeHalfSize);
    theIndex++;
    theTransformation.Apply(theCorner, thePoint);
    theCoordinate.SetU(1.0f);
    theCoordinate.SetV(1.0f);
    sEffectGroundBatch.mVertices->SetVertex(theColor, thePoint, theNormal, theCoordinate, inHeights[2], theIndex);
    theCorner.SetX(theNegativeHalfSize);
    theCorner.SetY(theNegativeHalfSize);
    theTransformation.Apply(theCorner, thePoint);
    theCoordinate.SetU(0.0f);
    theCoordinate.SetV(1.0f);
    theIndex++;
    sEffectGroundBatch.mVertices->SetVertex(theColor, thePoint, theNormal, theCoordinate, inHeights[3], theIndex);
    sEffectGroundBatch.mCount += 4;
}

// FUNCTION: EXE 0x503ac8
// Adds an upright quad from inFrom to inTo, inHeight tall above the ground line between them, to the ground batch,
// textured from inOrigin over inSize (EEE3DEnergyWave) (provisional names)
void AddGroundStrip(const GE3DPoint& inFrom, const GE3DPoint& inTo, float inHeight, const GEColor& inColor,
              const GETextureCoordinate& inOrigin, const GETextureCoordinate& inSize, float inAlpha, float inBrightness,
              float inAlphaReference)
{
    GE3DPoint theCorner;
    GEVector theUp(0.0f, -1.0f, 0.0f);
    GE3DPoint thePoint;
    GEVector theNormal;
    GETransformation theTransformation(false);
    GEColor theColor(inColor.GetRed() * inBrightness, inColor.GetGreen() * inBrightness, inColor.GetBlue() * inBrightness);
    unsigned long theIndex = sEffectGroundBatch.mCount;
    if (theIndex == 0x800) {
        FlushEffectGroundBatch();
        theIndex = 0;
    }
    if (inAlphaReference < sEffectGroundBatch.mAlphaReference)
        sEffectGroundBatch.mAlphaReference = inAlphaReference;
    float theDX = inTo.GetX() - inFrom.GetX();
    float theDY = inTo.GetY() - inFrom.GetY();
    float theHalfDX = theDX * 0.5f;
    float theHalfDY = theDY * 0.5f;
    GE3DPoint theCenter(inFrom.GetX() + theHalfDX, inFrom.GetY() + theHalfDY, inFrom.GetZ());
    theTransformation.SetOrientationYPR(0.0f, 0.0f, 0.0f);
    theTransformation.SetPosition(theCenter);
    theTransformation.SetElement(3, 0, 0.0f);
    theTransformation.SetElement(3, 1, 0.0f);
    theTransformation.SetElement(3, 2, 0.0f);
    theTransformation.SetElement(3, 3, 1.0f);
    theTransformation.Apply(theUp, theNormal);
    theCorner.SetX(theHalfDX);
    theCorner.SetY(theHalfDY);
    theCorner.SetZ(inTo.GetZ() - inFrom.GetZ() + inHeight);
    theTransformation.Apply(theCorner, thePoint);
    GETextureCoordinate theCoordinate(inOrigin.GetU(), inOrigin.GetV());
    sEffectGroundBatch.mVertices->SetVertex(theColor, thePoint, theNormal, theCoordinate, inAlpha, theIndex);
    theIndex++;
    float theBackX = theDX * -0.5f;
    float theBackY = theDY * -0.5f;
    theCorner.SetX(theBackX);
    theCorner.SetY(theBackY);
    theCorner.SetZ(inHeight);
    theTransformation.Apply(theCorner, thePoint);
    theCoordinate.SetU(inOrigin.GetU() + inSize.GetU());
    theCoordinate.SetV(inOrigin.GetV());
    sEffectGroundBatch.mVertices->SetVertex(theColor, thePoint, theNormal, theCoordinate, inAlpha, theIndex);
    theIndex++;
    theCorner.SetX(theBackX);
    theCorner.SetY(theBackY);
    theCorner.SetZ(0.0f);
    theTransformation.Apply(theCorner, thePoint);
    theCoordinate.SetU(inOrigin.GetU() + inSize.GetU());
    theCoordinate.SetV(inOrigin.GetV() + inSize.GetV());
    sEffectGroundBatch.mVertices->SetVertex(theColor, thePoint, theNormal, theCoordinate, inAlpha, theIndex);
    theCorner.SetX(theHalfDX);
    theCorner.SetY(theHalfDY);
    theCorner.SetZ(inTo.GetZ() - inFrom.GetZ());
    theTransformation.Apply(theCorner, thePoint);
    theCoordinate.SetU(inOrigin.GetU());
    theCoordinate.SetV(inOrigin.GetV() + inSize.GetV());
    theIndex++;
    sEffectGroundBatch.mVertices->SetVertex(theColor, thePoint, theNormal, theCoordinate, inAlpha, theIndex);
    sEffectGroundBatch.mCount += 4;
}
