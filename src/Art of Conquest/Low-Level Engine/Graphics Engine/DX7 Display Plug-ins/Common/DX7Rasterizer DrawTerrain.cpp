// Art of Conquest's functions of Low-Level Engine/Graphics Engine/DX7 Display Plug-ins/Common/DX7Rasterizer
// DrawTerrain.cpp (tools/game_switch.py): the terrain draw with a space map's materials first
#include <windows.h>
#include "gx/GX.h"

#include "dx7/DX7Rasterizer.h"
#include "dx7/DX7PolygonArray.h"
#include "dx7/DX7StandardVertexArray.h"
#include "dx7/DX7Surface.h"
#include "dx7/DX7Screen.h"

// A material's visible-polygon lists end with their polygon count, stored in the last (pointer) slot
static inline unsigned long DX7ListCount(const std::vector<GETerrainMesh::GETMPolygon*>& inList)
{
    return (unsigned long)reinterpret_cast<uintptr_t>(inList.back());
}
static inline void DX7SetListCount(std::vector<GETerrainMesh::GETMPolygon*>& ioList, unsigned long inCount)
{
    ioList.back() = reinterpret_cast<GETerrainMesh::GETMPolygon*>((uintptr_t)inCount);
}

extern unsigned long gLightsInUse[8];

// FUNCTION: DX7HR 0x10006c53
// Draws a material's NULL-terminated polygon list (count in its last element) in batches, with fog-darkened vertex
// colours; skips triangles whose vertices are all fully visible with no alpha
long DX7Rasterizer::DrawTerrainMaterial(GEViewport* inViewport, std::vector<GETerrainMesh::GETMPolygon*>& inPolygons,
                                        unsigned long inScreen)
{
    long theResult = kErrorOK;
    GEColor theColors[3];
    GETerrainMesh::GETMRenderVertex* theVertices[3];
    float theVisibilities[3];
    float theAlphas[3];
    std::vector<GETerrainMesh::GETMPolygon*>::iterator thePolygon = inPolygons.begin();
    unsigned long theRemaining = DX7ListCount(inPolygons) * 3;
    while (theRemaining > 0) {
        unsigned long theBatch = theRemaining;
        if (theBatch >= 0x960)
            theBatch = 0x960;
        theRemaining -= theBatch;
        unsigned long theVertexCount = 0;
        GXVERTEX_STD_COLOR* theBuffer;
        this->LockVB(theBatch, inScreen, theBuffer);
        theBuffer += this->mDX7ScreenStates[inScreen]->mVertexBufferPosition;
        while (*thePolygon != NULL && theBatch > 0) {
            GETerrainMesh::GETMPolygon* theTriangle = *thePolygon;
            bool theIsVisible = false;
            int i;
            for (i = 0; i < 3; i++) {
                theVertices[i] = theTriangle->mVertices[i];
                if (theVertices[i]->mVisibility >= 0.0f)
                    theVisibilities[i] = theVertices[i]->mVisibility;
                else
                    theVisibilities[i] = *theVertices[i]->mLinkedVisibility;
                if (theTriangle->mAlpha[i] >= 0.0f)
                    theAlphas[i] = theTriangle->mAlpha[i];
                else
                    theAlphas[i] = 1.0f - theVisibilities[i];
                if (theVisibilities[i] < 1.0f || theAlphas[i] > 0.0f)
                    theIsVisible = true;
            }
            if (theIsVisible) {
                for (i = 0; i < 3; i++) {
                    GETerrainMesh::GETMRenderVertex* theVertex = theVertices[i];
                    theBuffer->x = theVertex->mPoint.GetX();
                    theBuffer->y = theVertex->mPoint.GetY();
                    theBuffer->z = theVertex->mPoint.GetZ();
                    theBuffer->nx = 0.0f;
                    theBuffer->ny = 0.0f;
                    theBuffer->nz = 0.0f;
                    if (theTriangle->mAlpha[i] >= 0.0f)
                        theBuffer->color =
                            GXRGBA(UMFloatToLong(theVertex->mColor.GetRed() * theVisibilities[i] * 255.0f),
                                      UMFloatToLong(theVertex->mColor.GetGreen() * theVisibilities[i] * 255.0f),
                                      UMFloatToLong(theVertex->mColor.GetBlue() * theVisibilities[i] * 255.0f),
                                      UMFloatToLong(theAlphas[i] * 255.0f));
                    else
                        theBuffer->color = GXRGBA(UMFloatToLong(0.0f), UMFloatToLong(0.0f), UMFloatToLong(0.0f),
                                                     UMFloatToLong(theAlphas[i] * 255.0f));
                    theBuffer->tu = theTriangle->mUV[i].GetU();
                    theBuffer->tv = theTriangle->mUV[i].GetV();
                    theBuffer++;
                }
                theVertexCount += 3;
            }
            thePolygon++;
            theBatch -= 3;
        }
        theResult = this->UnlockVB(inScreen);
        if (theVertexCount > 0) {
            while (true) {
                if (this->mDX7ScreenStates[inScreen]->mDevice->DrawPrimitiveVB(GXPT_TRIANGLELIST,
                        this->mDX7ScreenStates[inScreen]->mVertexBuffer, this->mDX7ScreenStates[inScreen]->mVertexBufferPosition,
                        theVertexCount, 0) != GXERR_WASSTILLDRAWING)
                    break;
                PlatSleep(0);
            }
        }
        this->mDX7ScreenStates[inScreen]->mVertexBufferPosition += theVertexCount;
    }
    return theResult;
}

// The water animation clock: advanced by every TransformToCamera that animates the water.
static float sWaterTime = 0.0f;
