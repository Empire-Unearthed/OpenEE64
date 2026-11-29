// Art of Conquest's functions of Empire Earth/Graphics Thread/EEE3DFarm.cpp (tools/game_switch.py): the farm's crop
// variants by its drop site's tile, crops that do not sway when their texture loops, and the farm drawn at its unit's
// opacity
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
#include "lle/GEPolygonArray.h"
#include "lle/GEModelManager.h"
#include "lle/U2DPoint.h"
#include "ee/EEDoppelgangerManager.h"
#include "ee/EEDoppelganger.h"
#include "ee/EEE3DFarm.h"
#include "ee/EEAreaUtilities.h"
#include "ee/EEEffectKindIDs.h"

// 0x4407a0 / 0x440800 (.rdata, the unit's named constants)
const float kFarmEpsilon = 0.001f;

// 0x4bd920 (.data): the crop variant of a tile by (x / 2 % 4, y / 2 % 4) (provisional name)
static long sFarmTileVariant[4][4] = {{0, 1, 2, 4}, {4, 3, 0, 2}, {1, 2, 4, 0}, {2, 0, 3, 1}};
// 0x4bd960 / 0x4bd974 (.data): by the unit's mCloaked (0..4) (provisional names)
static long sFarmCropKind[5] = {0, 10, 6, 3, 1};
static long sFarmCropFrame[5] = {13, 7, 8, 11, 9};

static long FarmTileVariant(long inX, long inY);

// FUNCTION: EXE 0x4ee7cd
// Rebuilds the field's ground mesh over its tiles from the terrain heights and normals (also into the draw copy),
// places it and picks the ground texture from the variant of the farm's first drop site tile
long EEE3DFarm::BuildGroundModel()
{
    GETransformation theTransformation;
    GETerrainMesh& theMesh = gWorld.mMap->mTerrainMesh;
    GE3DPoint thePoint0;
    GE3DPoint thePoint1;
    GE3DPoint thePoint2;
    GE3DPoint thePoint3;
    GEVector theNormal0;
    GEVector theNormal1;
    GEVector theNormal2;
    GEVector theNormal3;
    GETextureCoordinate theCoordinate0;
    GETextureCoordinate theCoordinate1;
    GETextureCoordinate theCoordinate2;
    GETextureCoordinate theCoordinate3;
    float theSize = (float)this->mUnit->GetClass()->GetTileSize();
    float theScale = 1.0f / theSize;
    float theMaxHeight = 1.1754944e-38f;
    float theXOffset = (this->mArea.GetRight() - this->mArea.GetLeft() + 1.0f) * -0.5f;
    float theYOffset = (this->mArea.GetBottom() - this->mArea.GetTop() + 1.0f) * -0.5f;
    long theLeft = UMFloor(this->mArea.GetLeft());
    long theRight = UMFloor(this->mArea.GetRight());
    long theTop = UMFloor(this->mArea.GetTop());
    long thePolygonCount = UMFloor(this->mArea.GetRight() - this->mArea.GetLeft() + 1.0f) *
                           UMFloor(this->mArea.GetRight() - this->mArea.GetLeft() + 1.0f) * 2;
    long theVertexCount = this->mRowLength * this->mRowLength;
    float theCoordinateStep = 1.0f / (this->mRowLength - 1);
    if (this->mGroundModel)
        this->mGroundModel->Dereference();
    this->mGroundModel = gModelManager->CreateModel(thePolygonCount, theVertexCount, 1, 0, 1, 1,
                                            UString("farm ground model"), 0);
    this->mGroundModel->Reference();
    GEModel* theDummy = gModelManager->CreateSubModel(1, 3, 1, 0, 1, 0, 0, 0, this->mGroundModel);
    theDummy->Reference();
    theDummy->GetPolygonArray(0)->SetVertexIndex1(0, 0);
    theDummy->GetPolygonArray(0)->SetVertexIndex2(0, 1);
    theDummy->GetPolygonArray(0)->SetVertexIndex3(0, 2);
    {
        GE3DPoint theDummyPoint(0.0f, 0.0f, 0.0f);
        theDummy->GetVertexArray(0)->SetPoint(theDummyPoint, 0);
    }
    {
        GE3DPoint theDummyPoint(0.0001f, 0.0f, 0.0f);
        theDummy->GetVertexArray(0)->SetPoint(theDummyPoint, 1);
    }
    {
        GE3DPoint theDummyPoint(0.0f, 0.0001f, 0.0f);
        theDummy->GetVertexArray(0)->SetPoint(theDummyPoint, 2);
    }
    theDummy->GetVertexArray(0)->SetOpacity(0.0f, 0);
    theDummy->GetVertexArray(0)->SetOpacity(0.0f, 1);
    theDummy->GetVertexArray(0)->SetOpacity(0.0f, 2);
    theDummy->GetMaterial(0)->SetPolygonStartingIndex(0, 0);
    theDummy->GetMaterial(0)->SetPolygonRangeLength(1, 0);
    theDummy->GetMaterial(0)->SetVertexStartingIndex(0);
    theDummy->GetMaterial(0)->SetVertexRangeLength(3);
    float theBaseZ = theMesh.GetZ(UMFloorUnsigned(this->mArea.GetLeft()), UMFloorUnsigned(this->mArea.GetBottom()));
    this->mGroundModel->GetMaterial(0)->SetPolygonStartingIndex(0, 0);
    this->mGroundModel->GetMaterial(0)->SetPolygonRangeLength(thePolygonCount, 0);
    this->mGroundModel->GetMaterial(0)->SetVertexStartingIndex(0);
    this->mGroundModel->GetMaterial(0)->SetVertexRangeLength(theVertexCount);
    this->mGroundCopy->GetMaterial(0)->SetPolygonStartingIndex(0, 0);
    this->mGroundCopy->GetMaterial(0)->SetPolygonRangeLength(thePolygonCount, 0);
    this->mGroundCopy->GetMaterial(0)->SetVertexStartingIndex(0);
    this->mGroundCopy->GetMaterial(0)->SetVertexRangeLength(theVertexCount);
    long theVertex = 0;
    long thePolygon = 0;
    float theV = 0.0f;
    for (long y = UMFloor(this->mArea.GetBottom()); y >= theTop; y--) {
        float theU = 0.0f;
        float theY1 = (y - theTop + 1 + theYOffset) * theScale;
        float theY0 = (y - theTop + theYOffset) * theScale;
        for (long x = theLeft; x <= theRight; x++) {
            float theZ0 = theMesh.GetZ(x, y) - theBaseZ + kFarmEpsilon;
            float theZ1 = theMesh.GetZ(x, y + 1) - theBaseZ + kFarmEpsilon;
            float theZ2 = theMesh.GetZ(x + 1, y + 1) - theBaseZ + kFarmEpsilon;
            float theZ3 = theMesh.GetZ(x + 1, y) - theBaseZ + kFarmEpsilon;
            theNormal0 = *theMesh.GetVertexNormal(x, y);
            theNormal1 = *theMesh.GetVertexNormal(x, y + 1);
            theNormal2 = *theMesh.GetVertexNormal(x + 1, y + 1);
            theNormal3 = *theMesh.GetVertexNormal(x + 1, y);
            theMaxHeight = max(theMaxHeight, theZ0);
            theMaxHeight = max(theMaxHeight, theZ1);
            theMaxHeight = max(theMaxHeight, theZ2);
            theMaxHeight = max(theMaxHeight, theZ3);
            thePoint0.SetX((x - theLeft + theXOffset) * theScale);
            thePoint0.SetY(theY0);
            thePoint0.SetZ(theZ0 * theScale);
            thePoint1.SetX((x - theLeft + theXOffset) * theScale);
            thePoint1.SetY(theY1);
            thePoint1.SetZ(theZ1 * theScale);
            thePoint2.SetX((x - theLeft + 1 + theXOffset) * theScale);
            thePoint2.SetY(theY1);
            thePoint2.SetZ(theZ2 * theScale);
            thePoint3.SetX((x - theLeft + 1 + theXOffset) * theScale);
            thePoint3.SetY(theY0);
            thePoint3.SetZ(theZ3 * theScale);
            this->mGroundModel->GetVertexArray(0)->SetPoint(thePoint0, theVertex + this->mRowLength);
            this->mGroundModel->GetVertexArray(0)->SetPoint(thePoint1, theVertex);
            this->mGroundModel->GetVertexArray(0)->SetPoint(thePoint2, theVertex + 1);
            this->mGroundModel->GetVertexArray(0)->SetPoint(thePoint3, theVertex + this->mRowLength + 1);
            this->mGroundCopy->GetVertexArray(0)->SetPoint(thePoint0, theVertex + this->mRowLength);
            this->mGroundCopy->GetVertexArray(0)->SetPoint(thePoint1, theVertex);
            this->mGroundCopy->GetVertexArray(0)->SetPoint(thePoint2, theVertex + 1);
            this->mGroundCopy->GetVertexArray(0)->SetPoint(thePoint3, theVertex + this->mRowLength + 1);
            this->mGroundModel->GetVertexArray(0)->SetNormal(theNormal0, theVertex + this->mRowLength);
            this->mGroundModel->GetVertexArray(0)->SetNormal(theNormal1, theVertex);
            this->mGroundModel->GetVertexArray(0)->SetNormal(theNormal2, theVertex + 1);
            this->mGroundModel->GetVertexArray(0)->SetNormal(theNormal3, theVertex + this->mRowLength + 1);
            this->mGroundCopy->GetVertexArray(0)->SetNormal(theNormal0, theVertex + this->mRowLength);
            this->mGroundCopy->GetVertexArray(0)->SetNormal(theNormal1, theVertex);
            this->mGroundCopy->GetVertexArray(0)->SetNormal(theNormal2, theVertex + 1);
            this->mGroundCopy->GetVertexArray(0)->SetNormal(theNormal3, theVertex + this->mRowLength + 1);
            theCoordinate0 = GETextureCoordinate(theU, theV + theCoordinateStep);
            theCoordinate1 = GETextureCoordinate(theU + theCoordinateStep, theV + theCoordinateStep);
            theCoordinate2 = GETextureCoordinate(theU, theV);
            theCoordinate3 = GETextureCoordinate(theU + theCoordinateStep, theV);
            this->mGroundModel->GetVertexArray(0)->SetTextureCoordinate(theCoordinate2, theVertex);
            this->mGroundModel->GetVertexArray(0)->SetTextureCoordinate(theCoordinate3, theVertex + 1);
            this->mGroundModel->GetVertexArray(0)->SetTextureCoordinate(theCoordinate0, theVertex + this->mRowLength);
            this->mGroundModel->GetVertexArray(0)->SetTextureCoordinate(theCoordinate1, theVertex + this->mRowLength + 1);
            this->mGroundCopy->GetVertexArray(0)->SetTextureCoordinate(theCoordinate2, theVertex);
            this->mGroundCopy->GetVertexArray(0)->SetTextureCoordinate(theCoordinate3, theVertex + 1);
            this->mGroundCopy->GetVertexArray(0)->SetTextureCoordinate(theCoordinate0, theVertex + this->mRowLength);
            this->mGroundCopy->GetVertexArray(0)->SetTextureCoordinate(theCoordinate1, theVertex + this->mRowLength + 1);
            this->mGroundModel->GetPolygonArray(0)->SetVertexIndex1(thePolygon, theVertex + this->mRowLength);
            this->mGroundModel->GetPolygonArray(0)->SetVertexIndex2(thePolygon, theVertex + 1);
            this->mGroundModel->GetPolygonArray(0)->SetVertexIndex3(thePolygon, theVertex + this->mRowLength + 1);
            this->mGroundModel->GetPolygonArray(0)->SetVertexIndex1(thePolygon + 1, theVertex + this->mRowLength);
            this->mGroundModel->GetPolygonArray(0)->SetVertexIndex2(thePolygon + 1, theVertex);
            this->mGroundModel->GetPolygonArray(0)->SetVertexIndex3(thePolygon + 1, theVertex + 1);
            this->mGroundCopy->GetPolygonArray(0)->SetVertexIndex1(thePolygon, theVertex + this->mRowLength);
            this->mGroundCopy->GetPolygonArray(0)->SetVertexIndex2(thePolygon, theVertex + 1);
            this->mGroundCopy->GetPolygonArray(0)->SetVertexIndex3(thePolygon, theVertex + this->mRowLength + 1);
            this->mGroundCopy->GetPolygonArray(0)->SetVertexIndex1(thePolygon + 1, theVertex + this->mRowLength);
            this->mGroundCopy->GetPolygonArray(0)->SetVertexIndex2(thePolygon + 1, theVertex);
            this->mGroundCopy->GetPolygonArray(0)->SetVertexIndex3(thePolygon + 1, theVertex + 1);
            thePolygon += 2;
            theU += theCoordinateStep;
            theVertex++;
        }
        theVertex++;
        theV += theCoordinateStep;
    }
    theDummy->Dereference();
    this->mGroundModel->ComputeBoundingVolumes();
    this->mGroundCopy->ComputeBoundingVolumes();
    theTransformation.SetPosition(this->mArea.GetLeft() - theXOffset, this->mArea.GetTop() - theYOffset, theBaseZ);
    this->mGroundCopy->SetGraphicsPostModelTransform(theTransformation);
    this->mGroundCopy->SetGraphicsScale(theSize);
    this->mGroundCopy->PrepareTransforms();
    this->SetTransformation(theTransformation);
    this->mBoundingRadius = this->mGroundModel->GetBoundingRadius(0) * theSize;
    {
        std::vector<EEUnit*> theUnits;
        EEComplexUnit* theUnit = this->mUnit->mComplexUnit;
        if (EEGetFarmDropSites(theUnit, theUnits))
            theUnit->mCloaked = FarmTileVariant(theUnits[0]->mComplexUnit->GetTileX(), theUnits[0]->mComplexUnit->GetTileY());
        else
            theUnit->mCloaked = 0;
        GETexture* theTexture = this->mGraphicObject->mTextures[this->GetCropKind()];
        this->mGroundModel->GetMaterial(0)->SetTexture(theTexture, gScreenIndex);
        this->mGroundCopy->GetMaterial(0)->SetTexture(theTexture, gScreenIndex);
        return 0;
    }
}

// FUNCTION: EXE 0x4ef5dd
// Returns the crop variant (0..4) of a tile from its position in a 4 x 4 pattern of 2-tile blocks
static long FarmTileVariant(long inX, long inY)
{
    return sFarmTileVariant[(inX >> 1) & 3][(inY >> 1) & 3];
}

// FUNCTION: EXE 0x4ef5fa
// Builds the crop rows as a sub-model of the ground: per tile row, upright quads following the terrain, as many
// rows as the effect's first int parameter; textures them with the variant's crop frame
long EEE3DFarm::BuildCrops()
{
    GETransformation theTransformation;
    GE3DPoint thePoint0;
    GE3DPoint thePoint1;
    GE3DPoint thePoint2;
    GE3DPoint thePoint3;
    GETextureCoordinate theCoordinate0;
    GETextureCoordinate theCoordinate1;
    GETextureCoordinate theCoordinate2;
    GETextureCoordinate theCoordinate3;
    GEVector theNormal(1.0f, -1.0f, 1.0f);
    float theMaxHeight = 1.1754944e-38f;
    float theSize = (float)this->mUnit->GetClass()->GetTileSize();
    float theScale = 1.0f / theSize;
    float theStalkStep = 1.0f / (unsigned long)this->mGraphicEffect->mIntParam1;
    float theXOffset = (this->mArea.GetRight() - this->mArea.GetLeft() + 1.0f) * -0.5f;
    float theYOffset = (this->mArea.GetBottom() - this->mArea.GetTop() + 1.0f) * -0.5f;
    GETerrainMesh& theMesh = gWorld.mMap->mTerrainMesh;
    long theLeft = UMFloor(this->mArea.GetLeft());
    long theRight = UMFloor(this->mArea.GetRight());
    long theTop = UMFloor(this->mArea.GetTop());
    long thePolygonCount = UMFloor(this->mArea.GetRight() - this->mArea.GetLeft() + 1.0f) * UMFloor(this->mArea.GetRight() - this->mArea.GetLeft() + 1.0f) * (unsigned long)this->mGraphicEffect->mIntParam1 * 2;
    long theVertexCount = UMFloor(this->mArea.GetRight() - this->mArea.GetLeft() + 1.0f) * this->mRowLength * (unsigned long)this->mGraphicEffect->mIntParam1 * 2;
    theNormal.Normalize();
    GEModel* theModel = gModelManager->CreateSubModel(thePolygonCount, theVertexCount, 1, 0, 1, 0, 0, 0,
                                                   this->mGroundModel);
    float theBaseZ = theMesh.GetZ(UMFloorUnsigned(this->mArea.GetLeft()), UMFloorUnsigned(this->mArea.GetBottom()));
    theModel->GetMaterial(0)->SetPolygonStartingIndex(0, 0);
    theModel->GetMaterial(0)->SetPolygonRangeLength(thePolygonCount, 0);
    theModel->GetMaterial(0)->SetVertexStartingIndex(0);
    theModel->GetMaterial(0)->SetVertexRangeLength(theVertexCount);
    this->mCropsCopy->GetMaterial(0)->SetPolygonStartingIndex(0, 0);
    this->mCropsCopy->GetMaterial(0)->SetPolygonRangeLength(thePolygonCount, 0);
    this->mCropsCopy->GetMaterial(0)->SetVertexStartingIndex(0);
    this->mCropsCopy->GetMaterial(0)->SetVertexRangeLength(theVertexCount);
    long theVertex = 0;
    long thePolygon = 0;
    for (long y = UMFloor(this->mArea.GetBottom()); y >= theTop; y--) {
        float theStalkY = y - theStalkStep + 1.0f;
        for (unsigned long theStalk = 0; theStalk < (unsigned long)this->mGraphicEffect->mIntParam1; theStalk++) {
            float theU = 0.0f;
            float theY = (theYOffset + theStalkY - theTop) * theScale;
            for (long x = theLeft; x <= theRight; x++) {
                float theTileZ0 = theMesh.GetZ(x, y) - theBaseZ + kFarmEpsilon;
                float theTileZ1 = theMesh.GetZ(x, y + 1) - theBaseZ + kFarmEpsilon;
                float theTileZ2 = theMesh.GetZ(x + 1, y + 1) - theBaseZ + kFarmEpsilon;
                float theTileZ3 = theMesh.GetZ(x + 1, y) - theBaseZ + kFarmEpsilon;
                theMaxHeight = max(theMaxHeight, theTileZ0);
                theMaxHeight = max(theMaxHeight, theTileZ1);
                theMaxHeight = max(theMaxHeight, theTileZ2);
                theMaxHeight = max(theMaxHeight, theTileZ3);
                float theZ0 = theMesh.GetMeshZ((float)x, theStalkY) - theBaseZ + kFarmEpsilon;
                float theZ1 = theMesh.GetMeshZ((float)(x + 1), theStalkY) - theBaseZ + kFarmEpsilon;
                thePoint0.SetX((x - theLeft + theXOffset) * theScale);
                thePoint0.SetY(theY);
                thePoint0.SetZ(theZ0 * theScale);
                thePoint1.SetX((x - theLeft + theXOffset) * theScale);
                thePoint1.SetY(theY);
                thePoint1.SetZ((theZ0 + this->mGraphicEffect->GetSize()) * theScale);
                thePoint2.SetX((x - theLeft + 1 + theXOffset) * theScale);
                thePoint2.SetY(theY);
                thePoint2.SetZ((theZ1 + this->mGraphicEffect->GetSize()) * theScale);
                thePoint3.SetX((x - theLeft + 1 + theXOffset) * theScale);
                thePoint3.SetY(theY);
                thePoint3.SetZ(theZ1 * theScale);
                theModel->GetVertexArray(0)->SetOpacity(1.0f, theVertex);
                theModel->GetVertexArray(0)->SetOpacity(1.0f, theVertex + 1);
                theModel->GetVertexArray(0)->SetOpacity(1.0f, theVertex + this->mRowLength);
                theModel->GetVertexArray(0)->SetOpacity(1.0f, theVertex + this->mRowLength + 1);
                this->mCropsCopy->GetVertexArray(0)->SetOpacity(1.0f, theVertex);
                this->mCropsCopy->GetVertexArray(0)->SetOpacity(1.0f, theVertex + 1);
                this->mCropsCopy->GetVertexArray(0)->SetOpacity(1.0f, theVertex + this->mRowLength);
                this->mCropsCopy->GetVertexArray(0)->SetOpacity(1.0f, theVertex + this->mRowLength + 1);
                theModel->GetVertexArray(0)->SetPoint(thePoint0, theVertex + this->mRowLength);
                theModel->GetVertexArray(0)->SetPoint(thePoint1, theVertex);
                theModel->GetVertexArray(0)->SetPoint(thePoint2, theVertex + 1);
                theModel->GetVertexArray(0)->SetPoint(thePoint3, theVertex + this->mRowLength + 1);
                this->mCropsCopy->GetVertexArray(0)->SetPoint(thePoint0, theVertex + this->mRowLength);
                this->mCropsCopy->GetVertexArray(0)->SetPoint(thePoint1, theVertex);
                this->mCropsCopy->GetVertexArray(0)->SetPoint(thePoint2, theVertex + 1);
                this->mCropsCopy->GetVertexArray(0)->SetPoint(thePoint3, theVertex + this->mRowLength + 1);
                theModel->GetVertexArray(0)->SetNormal(theNormal, theVertex + this->mRowLength);
                theModel->GetVertexArray(0)->SetNormal(theNormal, theVertex);
                theModel->GetVertexArray(0)->SetNormal(theNormal, theVertex + 1);
                theModel->GetVertexArray(0)->SetNormal(theNormal, theVertex + this->mRowLength + 1);
                this->mCropsCopy->GetVertexArray(0)->SetNormal(theNormal, theVertex + this->mRowLength);
                this->mCropsCopy->GetVertexArray(0)->SetNormal(theNormal, theVertex);
                this->mCropsCopy->GetVertexArray(0)->SetNormal(theNormal, theVertex + 1);
                this->mCropsCopy->GetVertexArray(0)->SetNormal(theNormal, theVertex + this->mRowLength + 1);
                theCoordinate0 = GETextureCoordinate(theU, 0.0f);
                theCoordinate1 = GETextureCoordinate(theU + 2.0f, 0.0f);
                theCoordinate2 = GETextureCoordinate(theU, 1.0f);
                theCoordinate3 = GETextureCoordinate(theU + 2.0f, 1.0f);
                theModel->GetVertexArray(0)->SetTextureCoordinate(theCoordinate2, theVertex);
                theModel->GetVertexArray(0)->SetTextureCoordinate(theCoordinate3, theVertex + 1);
                theModel->GetVertexArray(0)->SetTextureCoordinate(theCoordinate0, theVertex + this->mRowLength);
                theModel->GetVertexArray(0)->SetTextureCoordinate(theCoordinate1, theVertex + this->mRowLength + 1);
                this->mCropsCopy->GetVertexArray(0)->SetTextureCoordinate(theCoordinate2, theVertex);
                this->mCropsCopy->GetVertexArray(0)->SetTextureCoordinate(theCoordinate3, theVertex + 1);
                this->mCropsCopy->GetVertexArray(0)->SetTextureCoordinate(theCoordinate0, theVertex + this->mRowLength);
                this->mCropsCopy->GetVertexArray(0)->SetTextureCoordinate(theCoordinate1, theVertex + this->mRowLength + 1);
                theModel->GetPolygonArray(0)->SetVertexIndex1(thePolygon, theVertex + this->mRowLength);
                theModel->GetPolygonArray(0)->SetVertexIndex2(thePolygon, theVertex);
                theModel->GetPolygonArray(0)->SetVertexIndex3(thePolygon, theVertex + this->mRowLength + 1);
                theModel->GetPolygonArray(0)->SetVertexIndex1(thePolygon + 1, theVertex);
                theModel->GetPolygonArray(0)->SetVertexIndex2(thePolygon + 1, theVertex + 1);
                theModel->GetPolygonArray(0)->SetVertexIndex3(thePolygon + 1, theVertex + this->mRowLength + 1);
                this->mCropsCopy->GetPolygonArray(0)->SetVertexIndex1(thePolygon, theVertex + this->mRowLength);
                this->mCropsCopy->GetPolygonArray(0)->SetVertexIndex2(thePolygon, theVertex);
                this->mCropsCopy->GetPolygonArray(0)->SetVertexIndex3(thePolygon, theVertex + this->mRowLength + 1);
                this->mCropsCopy->GetPolygonArray(0)->SetVertexIndex1(thePolygon + 1, theVertex);
                this->mCropsCopy->GetPolygonArray(0)->SetVertexIndex2(thePolygon + 1, theVertex + 1);
                this->mCropsCopy->GetPolygonArray(0)->SetVertexIndex3(thePolygon + 1, theVertex + this->mRowLength + 1);
                thePolygon += 2;
                theU += 2.0f;
                theVertex++;
            }
            theStalkY -= theStalkStep;
            theVertex += this->mRowLength + 1;
        }
    }
    theModel->ComputeBoundingVolumes();
    this->mCropsCopy->ComputeBoundingVolumes();
    theTransformation.SetPosition(this->mArea.GetLeft() - theXOffset, this->mArea.GetTop() - theYOffset, theBaseZ);
    this->mCropsCopy->SetGraphicsPostModelTransform(theTransformation);
    this->mCropsCopy->SetGraphicsScale(theSize);
    this->mCropsCopy->PrepareTransforms();
    GETexture* theTexture = this->mGraphicObject->mTextures[this->GetCropFrame()];
    theTexture->SetStageTextureAddressingMode(kAddressingWrap, -1);
    theModel->GetMaterial(0)->SetTexture(theTexture, gScreenIndex);
    this->mCropsCopy->GetMaterial(0)->SetTexture(theTexture, gScreenIndex);
    return 0;
}

// FUNCTION: EXE 0x4f0bdc
// Returns the ground texture index for the farm's crop variant
long EEE3DFarm::GetCropKind()
{
    return sFarmCropKind[this->mUnit->mComplexUnit->mCloaked];
}

// FUNCTION: EXE 0x4f0bf0
// Returns the crop texture index for the farm's crop variant
long EEE3DFarm::GetCropFrame()
{
    return sFarmCropFrame[this->mUnit->mComplexUnit->mCloaked];
}

// FUNCTION: EXE 0x4f0ce2
// Rebuilds a moved farm in free camera, then draws the ground (and the crops when shown) at the unit's opacity;
// restores the render state and returns the last draw result
long EEE3DFarm::DrawPass2()
{
    long theResult = 0;
    unsigned long theScreen = gScreenIndex;
    float theOpacity;
    Fn23CEE2(this->mUnit->mComplexUnit, false, theOpacity);
    if (gFreeCamera && this->HasMoved() && this->mUnit->GetTileX() != -10000 && this->mUnit->GetTileY() != -10000) {
        this->PlaceArea();
        this->SetUp();
        if (this->mUnit->mComplexUnit->mIsBuilt)
            this->BuildCrops();
    }
    if ((this->mUnit->mHitPoints > 0 || !gFreeCamera) && this->mUnit->GetTileX() != -10000 && this->mUnit->GetTileY() != -10000) {
        unsigned long theSource;
        unsigned long theDestination;
        gRasterizer->GetBlending(theSource, theDestination, theScreen);
        unsigned long theZBuffer = gRasterizer->GetZBuffer(theScreen);
        float theAlphaRefValue = gRasterizer->GetAlphaTestingRefValue(theScreen);
        if (this->mGraphicEffect->mGraphicObject)
            gRasterizer->SetAlphaTestingRefValue(this->mGraphicEffect->mGraphicObject->mAlphaReference, theScreen);
        else
            gRasterizer->SetAlphaTestingRefValue(0.0f, theScreen);
        gRasterizer->SetZBuffer(kZBufferTestAndWrite, theScreen);
        gRasterizer->SetBlending(kBlendSrcAlpha, kBlendInvSrcAlpha, theScreen);
        gRasterizer->SetShadingColorSource(0, theScreen);
        if (!this->mDoppelganger)
            SetTerrainLighting();
        else
            DimUnitLighting();
        this->mGroundCopy->SetOpacity(theOpacity);
        this->mCropsCopy->SetOpacity(theOpacity);
        bool theSorted = gOrthographicView;
        theResult = gRasterizer->Draw(this->mGroundCopy, theScreen, 1.0f, theSorted);
        if (this->mDrawCrops) {
            bool theSorted = gOrthographicView;
            theResult = gRasterizer->Draw(this->mCropsCopy, theScreen, 1.0f, theSorted);
        }
        gRasterizer->SetAlphaTestingRefValue(theAlphaRefValue, theScreen);
        gRasterizer->SetZBuffer(theZBuffer, theScreen);
        gRasterizer->SetBlending(theSource, theDestination, theScreen);
        gRasterizer->SetShadingColorSource(1, theScreen);
    }
    return theResult;
}

// FUNCTION: EXE 0x4f1043
// Ends with a dead farm unless a doppelganger remains; builds the crops once the farm is built and sways the crop
// tops around the shared circle; hands the ground model to the unit
long EEE3DFarm::Step()
{
    unsigned long i;
    long theResult = 0;
    GE3DPoint thePoint;
    GE3DPoint theBase;
    if (!EEE3DFarm::sCircleBuilt)
        EEE3DFarm::BuildCircle((float)this->mUnit->GetClass()->GetTileSize(), this->mGraphicEffect->GetParam3());
    if (this->mUnit->mHitPoints <= 0 && gDoppelgangerManager.HasDoppelganger(static_cast<EETile*>(this->mUnit->mTile), this->mUnit) != true) {
        theResult = 7;
    } else {
        EEComplexUnit* theUnit = this->mUnit->mComplexUnit;
        long theSize = theUnit->GetClass()->GetTileSize();
        if (this->mRebuild == true && theUnit->mIsBuilt == true) {
            this->BuildCrops();
            this->mRebuild = false;
        }
        this->mHasCrops = theUnit->mIsBuilt;
        if (this->mHasCrops) {
            GEModel* theCrops = this->mGroundModel->GetSubModel(0);
            if (!this->mGraphicObject->mLoops[this->GetCropFrame()]) {
                this->mPhase = gPhysics->GetTickTime() / this->mGraphicEffect->GetParam2() + this->mPhase;
                if (this->mPhase > 1.0) {
                    this->mSwayB++;
                    this->mSwayA--;
                    this->mPhase -= 1.0;
                    if (this->mSwayA < 0)
                        this->mSwayA = 0x3f;
                    this->mSwayA = this->mSwayA % 64;
                    this->mSwayB = this->mSwayB % 64;
                    unsigned long theCount = theCrops->GetVertexArray(0)->GetSize();
                    for (i = 0; i < theCount; i++) {
                        if (!(i % (this->mRowLength * 2) <= (unsigned long)theSize))
                            continue;
                        theCrops->GetVertexArray(0)->GetPoint(thePoint, i);
                        theCrops->GetVertexArray(0)->GetPoint(theBase, this->mRowLength + i);
                        long theIndex;
                        if ((i & 1) == 1)
                            theIndex = this->mSwayA;
                        else
                            theIndex = this->mSwayB;
                        thePoint.SetX(theBase.GetX() + EEE3DFarm::sCircle[theIndex].mX);
                        thePoint.SetY(theBase.GetY() + EEE3DFarm::sCircle[theIndex].mY);
                        theCrops->GetVertexArray(0)->SetPoint(thePoint, i);
                    }
                    theCrops->ComputeBoundingVolumes();
                }
            }
        }
        theUnit->SetScaledModel(this->mGroundModel);
    }
    return theResult;
}
