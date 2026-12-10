// The terrain kept on the GPU (dx7/DX7Ground.h; the project's own, not in the original): chunks of tiles built once
// into map-wide layers of optimized vertex buffers, drawn where they are in view, shaded on the GPU (GXGROUNDSTATE).
#include <windows.h>
#include <string.h>
#include <algorithm>
#include <map>
#include <vector>
#include "gx/GX.h"

#include "dx7/DX7Rasterizer.h"
#include "dx7/DX7StdColorVertexArray.h"
#include "dx7/DX7Ground.h"

// a chunk is this many tiles each way
static const long kChunkTiles = 32;
// the skirt reaches this far out from the map's edge, flat at height 0 past its first 5 tiles (the original's reaches
// the camera's rear clip depth, so far as the camera sees)
static const float kSkirtDepth = 1024.0f;
// a water vertex lies this far above or below its level at most (the ripple; its bounds are widened by it)
static const float kWaveRoom = 4.0f;
// the water mirrors the world (SetReflecting)
static bool sReflecting = false;

DX7Ground::DX7Ground()
    : mDirect3D(NULL), mMesh(NULL), mChunksWide(0), mChunksHigh(0), mPointsWide(0), mVisibilityWidth(0),
      mVisibilityHeight(0), mVisibilitySightSerial(0), mWaveTime(0.0f), mWaveWater(0.0f), mWaveSeabed(0.0f),
      mLightCount(0)
{
    memset(this->mAmbient, 0, sizeof(this->mAmbient));
    memset(this->mLightDirections, 0, sizeof(this->mLightDirections));
    memset(this->mLightColors, 0, sizeof(this->mLightColors));
}

DX7Ground::~DX7Ground()
{
    this->Clear();
}

void DX7Ground::SetLights(const float inAmbient[3], unsigned long inCount, const float inDirections[][3],
                          const float inColors[][3])
{
    memcpy(this->mAmbient, inAmbient, sizeof(this->mAmbient));
    this->mLightCount = inCount < 8 ? inCount : 8;
    for (unsigned long i = 0; i < this->mLightCount; i++) {
        memcpy(this->mLightDirections[i], inDirections[i], sizeof(this->mLightDirections[i]));
        memcpy(this->mLightColors[i], inColors[i], sizeof(this->mLightColors[i]));
    }
}

// lets go of every chunk, the layers, the skirt and the textures they drew with
void DX7Ground::Clear()
{
    for (std::map<LayerKey, Layer>::iterator i = this->mLayers.begin(); i != this->mLayers.end(); ++i)
        if (i->second.mBuffer)
            i->second.mBuffer->Release();
    this->mLayers.clear();
    this->mChunks.clear();
    if (this->mSkirt.mBuffer)
        this->mSkirt.mBuffer->Release();
    this->mSkirt = Skirt();
    for (size_t i = 0; i < this->mTextures.size(); i++)
        this->mTextures[i]->Dereference();
    this->mTextures.clear();
    this->mMesh = NULL;
    this->mChunksWide = this->mChunksHigh = this->mPointsWide = 0;
    this->mVisibilityWidth = this->mVisibilityHeight = 0;   // (the fog of war given anew: UpdateVisibility)
}

bool DX7Ground::LayerKey::operator<(const LayerKey& inOther) const
{
    if (this->mGroup != inOther.mGroup)
        return this->mGroup < inOther.mGroup;
    if (this->mTexture != inOther.mTexture)
        return this->mTexture < inOther.mTexture;
    return this->mWater < inOther.mWater;
}

// a vertex's packed colour: a colour and an opacity
static uint32_t GroundColor(const GEColor& inColor, float inAlpha)
{
    return GXRGBA(UMFloatToLong(inColor.GetRed() * 255.0f), UMFloatToLong(inColor.GetGreen() * 255.0f),
                  UMFloatToLong(inColor.GetBlue() * 255.0f), UMFloatToLong(inAlpha * 255.0f));
}

// a vertex of the map at the point inX, inY: its height and normal, a colour and an opacity, texture coordinates
static GXVERTEX_STD_COLOR GroundVertex(GETerrainMesh& inMesh, long inX, long inY, const GEColor& inColor, float inAlpha,
                                       const GETextureCoordinate& inUV)
{
    GXVERTEX_STD_COLOR theVertex;
    theVertex.x = (float)inX;
    theVertex.y = (float)inY;
    theVertex.z = inMesh.GetZ(inX, inY);
    const GEVector* theNormal = inMesh.GetVertexNormal(inX, inY);
    theVertex.nx = theNormal ? theNormal->GetX() : 0.0f;
    theVertex.ny = theNormal ? theNormal->GetY() : 0.0f;
    theVertex.nz = theNormal ? theNormal->GetZ() : 1.0f;
    theVertex.color = GroundColor(inColor, inAlpha);
    theVertex.tu = inUV.GetU();
    theVertex.tv = inUV.GetV();
    return theVertex;
}

// a tile's corners in GETMQuad's order: far, left, near, right
static const long kCornerX[4] = {1, 0, 0, 1};
static const long kCornerY[4] = {1, 1, 0, 0};

// the triangles of a tile as GETerrainMesh::AddTilePolys cuts them (corner indices, three each): one on the left or
// right map edge, else two, minus the one the top or bottom edge cuts; returns how many
static int TileTriangles(GETerrainMesh& inMesh, long inX, long inY, int (&outCorners)[6])
{
    static const int kRight[3] = {2, 1, 3}, kLeft[3] = {1, 0, 3}, kFar[3] = {2, 1, 0}, kNear[3] = {2, 0, 3};
    int theCount = 0;
    const int* theTriangles[2];
    if (inMesh.GetIsRightEdgeTile(inX, inY))
        theTriangles[theCount++] = kRight;
    else if (inMesh.GetIsLeftEdgeTile(inX, inY))
        theTriangles[theCount++] = kLeft;
    else {
        if (!inMesh.GetIsTopEdgeTile(inX, inY))
            theTriangles[theCount++] = kFar;
        if (!inMesh.GetIsBottomEdgeTile(inX, inY))
            theTriangles[theCount++] = kNear;
    }
    for (int i = 0; i < theCount; i++)
        for (int k = 0; k < 3; k++)
            outCorners[i * 3 + k] = theTriangles[i][k];
    return theCount;
}

// an optimized vertex buffer of inCount vertices, to be filled (NULL for none)
GXVertexBuffer* DX7Ground::NewBuffer(GXDevice* inDevice, unsigned long inCount)
{
    GXVERTEXBUFFERDESC theDescription;
    memset(&theDescription, 0, sizeof(theDescription));
    theDescription.dwSize = sizeof(theDescription);
    theDescription.dwCaps = GXVBCAPS_WRITEONLY;
    theDescription.dwFVF = GXFVF_XYZ | GXFVF_NORMAL | GXFVF_DIFFUSE | GXFVF_TEX1;
    theDescription.dwNumVertices = inCount;
    GXVertexBuffer* theBuffer = NULL;
    if (!inCount || !this->mDirect3D || this->mDirect3D->CreateVertexBuffer(&theDescription, &theBuffer, 0) != GX_OK)
        return NULL;
    return theBuffer;
}

// the bounds of some vertices (false: none)
static bool Bounds(const std::vector<GXVERTEX_STD_COLOR>& inVertices, float* outMinimum, float* outMaximum)
{
    for (int k = 0; k < 3; k++) {
        outMinimum[k] = 3.4e38f;
        outMaximum[k] = -3.4e38f;
    }
    for (size_t i = 0; i < inVertices.size(); i++) {
        const float theCoordinates[3] = {inVertices[i].x, inVertices[i].y, inVertices[i].z};
        for (int k = 0; k < 3; k++) {
            if (theCoordinates[k] < outMinimum[k])
                outMinimum[k] = theCoordinates[k];
            if (theCoordinates[k] > outMaximum[k])
                outMaximum[k] = theCoordinates[k];
        }
    }
    return !inVertices.empty();
}

// widens one bounds by another
static void Widen(float* ioMinimum, float* ioMaximum, const float* inMinimum, const float* inMaximum)
{
    for (int k = 0; k < 3; k++) {
        if (inMinimum[k] < ioMinimum[k])
            ioMinimum[k] = inMinimum[k];
        if (inMaximum[k] > ioMaximum[k])
            ioMaximum[k] = inMaximum[k];
    }
}

// builds a chunk's terrain and water from its tiles, layer by layer: each tile's textures (GetTilePasses), its faces
// (GetTileFaces) and its water; and the chunk's bounds
void DX7Ground::BuildChunk(GETerrainMesh& inMesh, size_t inChunk, std::map<LayerKey, Vertices>& outLayers)
{
    long theChunkX = (long)(inChunk % this->mChunksWide), theChunkY = (long)(inChunk / this->mChunksWide);
    GETerrainMesh::GETMTilePass thePasses[5];
    GETerrainMesh::GETMTileFace theFaces[GETerrainMesh::kMaximumTileFaces];
    int theCorners[6];
    long theEndY = (theChunkY + 1) * kChunkTiles;
    if (theEndY > (long)inMesh.GetTileRowCount())
        theEndY = (long)inMesh.GetTileRowCount();
    for (long y = theChunkY * kChunkTiles; y < theEndY; y++) {
        unsigned long theStart;
        unsigned long theCount;
        inMesh.GetTileRow(y, theStart, theCount);
        long theFirstX = (long)theStart > theChunkX * kChunkTiles ? (long)theStart : theChunkX * kChunkTiles;
        long theEndX = (long)(theStart + theCount) < (theChunkX + 1) * kChunkTiles ? (long)(theStart + theCount)
                                                                                     : (theChunkX + 1) * kChunkTiles;
        for (long x = theFirstX; x < theEndX; x++) {
            int theTriangles = TileTriangles(inMesh, x, y, theCorners);
            unsigned long thePassCount = inMesh.GetTilePasses(x, y, thePasses);
            for (unsigned long k = 0; k < thePassCount; k++) {
                LayerKey theKey = {2, thePasses[k].mTexture, 0};
                Vertices& theVertices = outLayers[theKey];
                for (int i = 0; i < theTriangles * 3; i++) {
                    int c = theCorners[i];
                    long theX = x + kCornerX[c], theY = y + kCornerY[c];
                    theVertices.push_back(GroundVertex(inMesh, theX, theY, inMesh.GetVertexColor(theX, theY),
                                                       thePasses[k].mAlpha[c], thePasses[k].mUV[c]));
                }
            }
            unsigned long theFaceCount = inMesh.GetTileFaces(x, y, theFaces);
            for (unsigned long f = 0; f < theFaceCount; f++) {
                const GETerrainMesh::GETMTileFace& theFace = theFaces[f];
                LayerKey theKey = {theFace.mKind == GETerrainMesh::kFaceFog ? 1ul : theFace.mDrawnFirst ? 0ul : 2ul,
                                   theFace.mTexture, 0};
                Vertices& theVertices = outLayers[theKey];
                for (int k = 0; k < 3; k++) {
                    GXVERTEX_STD_COLOR theVertex;
                    theVertex.x = theFace.mPoint[k][0];
                    theVertex.y = theFace.mPoint[k][1];
                    theVertex.z = theFace.mPoint[k][2];
                    theVertex.nx = theFace.mNormal[k][0];
                    theVertex.ny = theFace.mNormal[k][1];
                    theVertex.nz = theFace.mNormal[k][2];
                    theVertex.color = GroundColor(theFace.mColor[k], theFace.mAlpha[k]);
                    theVertex.tu = theFace.mUV[k].GetU();
                    theVertex.tv = theFace.mUV[k].GetV();
                    theVertices.push_back(theVertex);
                }
            }
            // (a space map has no water drawn: Art of Conquest's UpdateVisibleTerrain lays none)
            if (inMesh.GetIsSpaceMap() || !inMesh.GetIsWaterTile(x, y))
                continue;
            // the water's quad as UpdateVisibleTerrain lays it: the texture whole on the tile, half opaque but at the
            // corners its shoreline bits clear; its height the ground's, which the shader takes to the water's level
            static const GETextureCoordinate kWaterUV[4] = {
                GETextureCoordinate(1.0f, 0.0f), GETextureCoordinate(0.0f, 0.0f), GETextureCoordinate(0.0f, 1.0f),
                GETextureCoordinate(1.0f, 1.0f)};
            static const unsigned char kShoreBit[4] = {8, 4, 2, 16};
            unsigned char theWaterInfo = inMesh.GetWaterInfo(x, y);
            LayerKey theKey = {3, NULL, inMesh.GetWaterTextureIndex(x, y)};
            Vertices& theVertices = outLayers[theKey];
            for (int i = 0; i < theTriangles * 3; i++) {
                int c = theCorners[i];
                long theX = x + kCornerX[c], theY = y + kCornerY[c];
                GXVERTEX_STD_COLOR theVertex = GroundVertex(inMesh, theX, theY, inMesh.GetWaterColor(theX, theY),
                                                            (theWaterInfo & kShoreBit[c]) ? 0.0f : 0.5f, kWaterUV[c]);
                theVertex.nx = theVertex.ny = 0.0f;   // (the water is lit as level: GXGROUND_WATER)
                theVertex.nz = 1.0f;
                theVertices.push_back(theVertex);
            }
        }
    }
    Chunk& theChunk = this->mChunks[inChunk];
    theChunk.mHasTerrain = theChunk.mHasWater = false;
    for (std::map<LayerKey, Vertices>::iterator i = outLayers.begin(); i != outLayers.end(); ++i) {
        float theMinimum[3], theMaximum[3];
        if (!Bounds(i->second, theMinimum, theMaximum))
            continue;
        bool theWater = i->first.mGroup == 3;
        bool& theHas = theWater ? theChunk.mHasWater : theChunk.mHasTerrain;
        float* theChunkMinimum = theWater ? theChunk.mWaterMinimum : theChunk.mTerrainMinimum;
        float* theChunkMaximum = theWater ? theChunk.mWaterMaximum : theChunk.mTerrainMaximum;
        if (!theHas) {
            memcpy(theChunkMinimum, theMinimum, sizeof(theMinimum));
            memcpy(theChunkMaximum, theMaximum, sizeof(theMaximum));
            theHas = true;
        } else
            Widen(theChunkMinimum, theChunkMaximum, theMinimum, theMaximum);
    }
    if (theChunk.mHasWater) {
        theChunk.mWaterMinimum[2] = -kWaveRoom;   // (the water is drawn at its level, rippled)
        theChunk.mWaterMaximum[2] = kWaveRoom;
    }
    theChunk.mTerrainMinimum[2] -= kWaveRoom;   // (the seabed ripples)
    theChunk.mDirty = false;
}

// puts a chunk's triangles in its room in a layer (that they fit), the rest of the room triangles of no area, and
// gives the GPU that room
void DX7Ground::PutSlot(Layer& ioLayer, size_t inChunk, const Vertices& inVertices)
{
    Slot& theSlot = ioLayer.mSlots[inChunk];
    if (!ioLayer.mBuffer || !theSlot.mRoom)
        return;
    GXVERTEX_STD_COLOR* theTo = (GXVERTEX_STD_COLOR*)ioLayer.mBuffer->mVertices + theSlot.mFirst;
    if (!inVertices.empty())
        memcpy(theTo, &inVertices[0], inVertices.size() * sizeof(GXVERTEX_STD_COLOR));
    GXVERTEX_STD_COLOR theNothing;
    if (inVertices.empty())
        memset(&theNothing, 0, sizeof(theNothing));
    else
        theNothing = inVertices[0];
    for (unsigned long i = (unsigned long)inVertices.size(); i < theSlot.mRoom; i++)
        theTo[i] = theNothing;
    theSlot.mCount = (unsigned long)inVertices.size();
    ioLayer.mBuffer->UnlockRange(theSlot.mFirst, theSlot.mRoom);
}

// lays a layer out anew: each chunk's triangles (those of ioNew, else those it had) in room a quarter larger, chunk
// after chunk, in a vertex buffer of its own
void DX7Ground::LayOut(GXDevice* inDevice, Layer& ioLayer, std::map<size_t, Vertices>& ioNew)
{
    size_t theChunks = this->mChunks.size();
    std::vector<Slot> theSlots(theChunks);
    unsigned long theTotal = 0;
    for (size_t c = 0; c < theChunks; c++) {
        std::map<size_t, Vertices>::iterator theFound = ioNew.find(c);
        unsigned long theCount = theFound != ioNew.end() ? (unsigned long)theFound->second.size()
                                 : c < ioLayer.mSlots.size() ? ioLayer.mSlots[c].mCount : 0;
        theSlots[c].mFirst = theTotal;
        theSlots[c].mCount = theCount;
        theSlots[c].mRoom = theCount ? theCount + (theCount / 4 + 2) / 3 * 3 : 0;
        theTotal += theSlots[c].mRoom;
    }
    GXVertexBuffer* theBuffer = this->NewBuffer(inDevice, theTotal);
    if (theBuffer) {
        GXVERTEX_STD_COLOR* theTo = (GXVERTEX_STD_COLOR*)theBuffer->mVertices;
        for (size_t c = 0; c < theChunks; c++) {
            const Slot& theSlot = theSlots[c];
            if (!theSlot.mRoom)
                continue;
            std::map<size_t, Vertices>::iterator theFound = ioNew.find(c);
            const GXVERTEX_STD_COLOR* theFrom = theFound != ioNew.end() ? &theFound->second[0]
                : (const GXVERTEX_STD_COLOR*)ioLayer.mBuffer->mVertices + ioLayer.mSlots[c].mFirst;
            memcpy(theTo + theSlot.mFirst, theFrom, theSlot.mCount * sizeof(GXVERTEX_STD_COLOR));
            for (unsigned long i = theSlot.mCount; i < theSlot.mRoom; i++)
                theTo[theSlot.mFirst + i] = theFrom[0];
        }
        theBuffer->Optimize(inDevice, 0);
    }
    if (ioLayer.mBuffer)
        ioLayer.mBuffer->Release();
    ioLayer.mBuffer = theBuffer;
    ioLayer.mSlots.swap(theSlots);
}

// builds the black skirt round the map: from each edge point of the map's diamond down to height 0 over 5 tiles, then
// out flat to the horizon, as GETerrainMesh's Generate*EdgePolygons lay it towards the camera; and a wedge out from
// each of the diamond's corners. The edges' points: the left edge's lie on x + y = mLeftEdge + 1, the right edge's on
// x + y = mRightEdge + 1, the top edge's on y - x = mTopEdge, the bottom edge's on x - y = mBottomEdge (the far sides
// of the edge tiles' triangles, AddTilePolys)
void DX7Ground::BuildSkirt(GXDevice* inDevice, GETerrainMesh& inMesh)
{
    std::vector<GXVERTEX_STD_COLOR> theVertices;
    GXVERTEX_STD_COLOR theVertex;
    memset(&theVertex, 0, sizeof(theVertex));
    theVertex.nz = 1.0f;
    theVertex.color = GXRGBA(0, 0, 0, 255);
    struct Edge {
        long mDirectionX, mDirectionY;   // out of the map
        long mStepX, mStepY;             // along the edge
    };
    // the edges' points, found from the tiles: each edge tile's outer side
    std::vector<std::pair<long, long> > thePoints[4];   // left, right, top, bottom
    static const Edge kEdges[4] = {{-1, -1, 1, -1}, {1, 1, 1, -1}, {-1, 1, 1, 1}, {1, -1, 1, 1}};
    for (unsigned long y = 0; y < inMesh.GetTileRowCount(); y++) {
        unsigned long theStart;
        unsigned long theCount;
        inMesh.GetTileRow(y, theStart, theCount);
        for (unsigned long x = theStart; x < theStart + theCount; x++) {
            if (inMesh.GetIsLeftEdgeTile(x, y))
                thePoints[0].push_back(std::make_pair((long)x, (long)y + 1));
            else if (inMesh.GetIsRightEdgeTile(x, y))
                thePoints[1].push_back(std::make_pair((long)x, (long)y + 1));
            else {
                if (inMesh.GetIsTopEdgeTile(x, y))
                    thePoints[2].push_back(std::make_pair((long)x, (long)y));
                if (inMesh.GetIsBottomEdgeTile(x, y))
                    thePoints[3].push_back(std::make_pair((long)x, (long)y));
            }
        }
    }
    std::map<std::pair<long, long>, std::vector<int> > theCorners;   // a point on two edges: those edges
    for (int e = 0; e < 4; e++) {
        if (inMesh.GetIsSpaceMap() && e != 3)
            continue;   // (a space map's skirt is behind it only: the back edge's)
        const Edge& theEdge = kEdges[e];
        for (size_t i = 0; i < thePoints[e].size(); i++) {
            long theX = thePoints[e][i].first, theY = thePoints[e][i].second;
            long theNextX = theX + theEdge.mStepX, theNextY = theY + theEdge.mStepY;
            if (!inMesh.GetIsValidPoint(theX, theY) || !inMesh.GetIsValidPoint(theNextX, theNextY))
                continue;
            theCorners[std::make_pair(theX, theY)].push_back(e);
            theCorners[std::make_pair(theNextX, theNextY)].push_back(e);
            // the strip from this point to the next: down to 0 over 5 tiles, then out flat
            const float theInner[2][3] = {{(float)theX, (float)theY, inMesh.GetZ(theX, theY)},
                                          {(float)theNextX, (float)theNextY, inMesh.GetZ(theNextX, theNextY)}};
            float theRing[3][2][3];
            for (int p = 0; p < 2; p++) {
                float theDistance[3] = {0.0f, 5.0f, kSkirtDepth};
                for (int r = 0; r < 3; r++) {
                    theRing[r][p][0] = theInner[p][0] + theEdge.mDirectionX * theDistance[r];
                    theRing[r][p][1] = theInner[p][1] + theEdge.mDirectionY * theDistance[r];
                    theRing[r][p][2] = r == 0 ? theInner[p][2] : 0.0f;
                }
            }
            for (int r = 0; r < 2; r++) {
                static const int kQuad[6][2] = {{0, 0}, {0, 1}, {1, 1}, {0, 0}, {1, 1}, {1, 0}};   // (ring step, point)
                for (int i = 0; i < 6; i++) {
                    const float* p = theRing[r + kQuad[i][0]][kQuad[i][1]];
                    theVertex.x = p[0];
                    theVertex.y = p[1];
                    theVertex.z = p[2];
                    theVertices.push_back(theVertex);
                }
            }
        }
    }
    // the diamond's corners: a point two edges leave from, filled between them
    for (std::map<std::pair<long, long>, std::vector<int> >::iterator i = theCorners.begin(); i != theCorners.end();
         ++i) {
        std::vector<int>& theEdges = i->second;
        std::sort(theEdges.begin(), theEdges.end());
        theEdges.erase(std::unique(theEdges.begin(), theEdges.end()), theEdges.end());
        if (theEdges.size() != 2)
            continue;
        long theX = i->first.first, theY = i->first.second;
        const Edge& a = kEdges[theEdges[0]];
        const Edge& b = kEdges[theEdges[1]];
        const float theCorner[3] = {(float)theX, (float)theY, inMesh.GetZ(theX, theY)};
        const float theNearA[3] = {theX + a.mDirectionX * 5.0f, theY + a.mDirectionY * 5.0f, 0.0f};
        const float theNearB[3] = {theX + b.mDirectionX * 5.0f, theY + b.mDirectionY * 5.0f, 0.0f};
        const float theFarA[3] = {theX + a.mDirectionX * kSkirtDepth, theY + a.mDirectionY * kSkirtDepth, 0.0f};
        const float theFarB[3] = {theX + b.mDirectionX * kSkirtDepth, theY + b.mDirectionY * kSkirtDepth, 0.0f};
        const float* theTriangles[9] = {theCorner, theNearA, theNearB, theNearA, theFarA, theFarB,
                                        theNearA, theFarB, theNearB};
        for (int k = 0; k < 9; k++) {
            theVertex.x = theTriangles[k][0];
            theVertex.y = theTriangles[k][1];
            theVertex.z = theTriangles[k][2];
            theVertices.push_back(theVertex);
        }
    }
    if (this->mSkirt.mBuffer)
        this->mSkirt.mBuffer->Release();
    this->mSkirt.mCount = (unsigned long)theVertices.size();
    this->mSkirt.mBuffer = this->NewBuffer(inDevice, this->mSkirt.mCount);
    if (!this->mSkirt.mBuffer)
        return;
    memcpy(this->mSkirt.mBuffer->mVertices, &theVertices[0], theVertices.size() * sizeof(GXVERTEX_STD_COLOR));
    this->mSkirt.mBuffer->Optimize(inDevice, 0);
    Bounds(theVertices, this->mSkirt.mMinimum, this->mSkirt.mMaximum);
}

// keeps the chunks the mesh's: all of them built anew for another mesh or when all of it changed, else the chunks
// round each changed point (a point's height moves its neighbours' normals, and a tile's texture shows on its
// neighbours' corners). A chunk built anew goes into its room in each layer; a layer it outgrows (or a new one) is laid
// out anew, once, with all the chunks built anew
void DX7Ground::Update(GXDevice* inDevice, GETerrainMesh& inMesh)
{
    bool theAll = inMesh.TakeChanges(this->mChanges);
    if (&inMesh != this->mMesh || theAll) {
        this->Clear();
        this->mMesh = &inMesh;
        long theWidth = 0;
        for (unsigned long y = 0; y < inMesh.GetTileRowCount(); y++) {
            unsigned long theStart;
            unsigned long theCount;
            inMesh.GetTileRow(y, theStart, theCount);
            if ((long)(theStart + theCount) > theWidth)
                theWidth = (long)(theStart + theCount);
        }
        this->mPointsWide = theWidth + 1;
        this->mChunksWide = (theWidth + kChunkTiles - 1) / kChunkTiles;
        this->mChunksHigh = ((long)inMesh.GetTileRowCount() + kChunkTiles - 1) / kChunkTiles;
        this->mChunks.resize((size_t)this->mChunksWide * this->mChunksHigh);
        this->BuildSkirt(inDevice, inMesh);
    } else {
        bool theEdge = false;
        for (size_t i = 0; i < this->mChanges.size(); i++) {
            long theX = (long)(this->mChanges[i] & 0xffff), theY = (long)(this->mChanges[i] >> 16);
            for (long theTileY = theY - 2; theTileY <= theY + 1; theTileY++)
                for (long theTileX = theX - 2; theTileX <= theX + 1; theTileX++) {
                    if (theTileX < 0 || theTileY < 0)
                        continue;
                    long theChunkX = theTileX / kChunkTiles, theChunkY = theTileY / kChunkTiles;
                    if (theChunkX < this->mChunksWide && theChunkY < this->mChunksHigh)
                        this->mChunks[(size_t)theChunkY * this->mChunksWide + theChunkX].mDirty = true;
                    if (inMesh.GetIsValidTile(theTileX, theTileY) && inMesh.GetIsEdgeTile(theTileX, theTileY))
                        theEdge = true;
                }
        }
        if (theEdge)
            this->BuildSkirt(inDevice, inMesh);
    }
    std::map<LayerKey, std::map<size_t, Vertices> > theLaidAnew;   // the layers to lay out anew, with their chunks
    for (size_t c = 0; c < this->mChunks.size(); c++) {
        if (!this->mChunks[c].mDirty)
            continue;
        std::map<LayerKey, Vertices> theLayers;
        this->BuildChunk(inMesh, c, theLayers);
        // the layers the chunk had triangles in and has none now: its room in them emptied
        static const Vertices kNone;
        for (std::map<LayerKey, Layer>::iterator i = this->mLayers.begin(); i != this->mLayers.end(); ++i)
            if (c < i->second.mSlots.size() && i->second.mSlots[c].mCount &&
                theLayers.find(i->first) == theLayers.end()) {
                if (theLaidAnew.find(i->first) != theLaidAnew.end())
                    theLaidAnew[i->first][c];   // (laid out anew: its triangles none)
                else
                    this->PutSlot(i->second, c, kNone);
            }
        for (std::map<LayerKey, Vertices>::iterator i = theLayers.begin(); i != theLayers.end(); ++i) {
            std::map<LayerKey, Layer>::iterator theLayer = this->mLayers.find(i->first);
            if (theLayer == this->mLayers.end()) {
                // a new layer: its shading, and its texture referenced while the layers draw with it
                Layer& theNew = this->mLayers[i->first];
                theNew.mMode = i->first.mGroup == 1 ? GXGROUND_FOG : i->first.mGroup == 3 ? GXGROUND_WATER
                                                                                          : GXGROUND_TERRAIN;
                if (i->first.mTexture != NULL) {
                    i->first.mTexture->Reference();
                    this->mTextures.push_back(i->first.mTexture);
                }
                theLayer = this->mLayers.find(i->first);
            }
            Layer& theOld = theLayer->second;
            if (theLaidAnew.find(i->first) != theLaidAnew.end() || !theOld.mBuffer || c >= theOld.mSlots.size() ||
                i->second.size() > theOld.mSlots[c].mRoom)
                theLaidAnew[i->first][c].swap(i->second);
            else
                this->PutSlot(theOld, c, i->second);
        }
    }
    for (std::map<LayerKey, std::map<size_t, Vertices> >::iterator i = theLaidAnew.begin(); i != theLaidAnew.end();
         ++i)
        this->LayOut(inDevice, this->mLayers[i->first], i->second);
}

// gives the device the map's fog of war, a byte a tile: the rows that changed since it was given last (all of them for
// a map of another size or another mesh); nothing while no tile's sight count changed (GetSightSerial)
void DX7Ground::UpdateVisibility(GXDevice* inDevice, GETerrainMesh& inMesh)
{
    unsigned long theSightSerial = inMesh.GetSightSerial();
    unsigned long theWidth = this->mPointsWide < GXGROUND_VISIBILITY_SIZE ? this->mPointsWide
                                                                          : GXGROUND_VISIBILITY_SIZE;
    unsigned long theHeight = inMesh.GetTileRowCount() < GXGROUND_VISIBILITY_SIZE ? inMesh.GetTileRowCount()
                                                                                    : GXGROUND_VISIBILITY_SIZE;
    bool theAll = theWidth != this->mVisibilityWidth || theHeight != this->mVisibilityHeight;
    if (!theAll && theSightSerial == this->mVisibilitySightSerial)
        return;
    this->mVisibilitySightSerial = theSightSerial;
    if (theAll) {
        this->mVisibility.assign((size_t)theWidth * theHeight, 0);
        this->mVisibilityWidth = theWidth;
        this->mVisibilityHeight = theHeight;
    }
    unsigned long theFirst = theAll ? 0 : theHeight;
    unsigned long theLast = theAll ? theHeight : 0;
    for (unsigned long y = 0; y < theHeight; y++) {
        unsigned long theStart;
        unsigned long theCount;
        inMesh.GetTileRow(y, theStart, theCount);
        if (theStart >= theWidth)
            continue;
        unsigned long theEnd = theStart + theCount < theWidth ? theStart + theCount : theWidth;
        // (the row's sight counts read in place, 2 shorts a tile apart; the row marked once it differs)
        const unsigned short* theSights = inMesh.GetTileReferenceCounts(y);
        unsigned char* theRow = &this->mVisibility[(size_t)y * theWidth];
        bool theChanged = false;
        for (unsigned long x = theStart; x < theEnd; x++) {
            unsigned long theSight = theSights[(x - theStart) * 2];
            unsigned char theValue = theSight > 1 ? 255 : theSight == 1 ? 128 : 0;
            theChanged |= theRow[x] != theValue;
            theRow[x] = theValue;
        }
        if (theChanged) {
            if (y < theFirst)
                theFirst = y;
            if (y + 1 > theLast)
                theLast = y + 1;
        }
    }
    if (theFirst < theLast)
        inDevice->SetGroundVisibility(&this->mVisibility[0], theWidth, theHeight, theFirst, theLast - theFirst);
}

void DX7Ground::SetState(GXDevice* inDevice, GETerrainMesh& inMesh, unsigned long inMode)
{
    GXGROUNDSTATE theState;
    memset(&theState, 0, sizeof(theState));
    theState.dwMode = inMode;
    memcpy(theState.dvAmbient, this->mAmbient, sizeof(theState.dvAmbient));
    theState.dwLightCount = this->mLightCount;
    memcpy(theState.dvLightDirection, this->mLightDirections, sizeof(theState.dvLightDirection));
    memcpy(theState.dvLightColor, this->mLightColors, sizeof(theState.dvLightColor));
    theState.dvWaveTime = this->mWaveTime;
    theState.dvWaveWater = this->mWaveWater;
    theState.dvWaveSeabed = this->mWaveSeabed;
    theState.bAllVisible = inMesh.GetIsAllVisible();
    inDevice->SetGroundState(&theState);
}

// whether any of some bounds may be in view: none of their corners inside, all of them past one side of the view
// (inViewProjection: the device's view and projection, row vectors)
static bool IsInView(const float* inViewProjection, const float* inMinimum, const float* inMaximum)
{
    const float* M = inViewProjection;
    unsigned long theAll = 0x3f;
    for (int i = 0; i < 8; i++) {
        float p[3] = {(i & 1) ? inMaximum[0] : inMinimum[0], (i & 2) ? inMaximum[1] : inMinimum[1],
                      (i & 4) ? inMaximum[2] : inMinimum[2]};
        float x = p[0] * M[0] + p[1] * M[4] + p[2] * M[8] + M[12];
        float y = p[0] * M[1] + p[1] * M[5] + p[2] * M[9] + M[13];
        float z = p[0] * M[2] + p[1] * M[6] + p[2] * M[10] + M[14];
        float w = p[0] * M[3] + p[1] * M[7] + p[2] * M[11] + M[15];
        unsigned long theOut = (x < -w ? 1u : 0u) | (x > w ? 2u : 0u) | (y < -w ? 4u : 0u) | (y > w ? 8u : 0u) |
                               (z < 0.0f ? 16u : 0u) | (z > w ? 32u : 0u);
        theAll &= theOut;
        if (!theAll)
            return true;
    }
    return theAll == 0;
}

// the device's view and projection, multiplied (row vectors)
static void ViewProjection(GXDevice* inDevice, float* outMatrix)
{
    GXMATRIX theView;
    GXMATRIX theProjection;
    inDevice->GetTransform(GXTS_VIEW, &theView);
    inDevice->GetTransform(GXTS_PROJECTION, &theProjection);
    const float* V = &theView._11;
    const float* P = &theProjection._11;
    for (int r = 0; r < 4; r++)
        for (int c = 0; c < 4; c++)
            outMatrix[r * 4 + c] = V[r * 4] * P[c] + V[r * 4 + 1] * P[4 + c] + V[r * 4 + 2] * P[8 + c] +
                                   V[r * 4 + 3] * P[12 + c];
}

// whether terrain within the bounds, out of view, has its mirror image in it: what of it is over the water's level
// (z 0), mirrored about it
static bool IsMirrorInView(const float* inViewProjection, const float* inMinimum, const float* inMaximum)
{
    if (inMaximum[2] <= 0.0f || IsInView(inViewProjection, inMinimum, inMaximum))
        return false;
    float theMinimum[3] = {inMinimum[0], inMinimum[1], -inMaximum[2]};
    float theMaximum[3] = {inMaximum[0], inMaximum[1], -(std::max)(inMinimum[2], 0.0f)};
    return IsInView(inViewProjection, theMinimum, theMaximum);
}

// draws the layers of the terrain (or the water), each with its texture: the rooms of the chunks in view (inMirrored:
// of the terrain's chunks out of view whose mirror images are in it), those side by side in one draw; returns the
// triangles drawn
unsigned long DX7Ground::DrawLayers(DX7Rasterizer& inRasterizer, GXDevice* inDevice, GETerrainMesh& inMesh,
                                    unsigned long inScreen, bool inWater, bool inMirrored)
{
    float theViewProjection[16];
    ViewProjection(inDevice, theViewProjection);
    static std::vector<unsigned char> sSeen;
    sSeen.resize(this->mChunks.size());
    for (size_t c = 0; c < this->mChunks.size(); c++) {
        const Chunk& theChunk = this->mChunks[c];
        if (inMirrored)
            sSeen[c] = theChunk.mHasTerrain &&
                       IsMirrorInView(theViewProjection, theChunk.mTerrainMinimum, theChunk.mTerrainMaximum);
        else
            sSeen[c] = inWater ? theChunk.mHasWater &&
                                     IsInView(theViewProjection, theChunk.mWaterMinimum, theChunk.mWaterMaximum)
                               : theChunk.mHasTerrain &&
                                     IsInView(theViewProjection, theChunk.mTerrainMinimum, theChunk.mTerrainMaximum);
    }
    std::vector<GETerrainMesh::GETMMaterial>& theWater = inMesh.GetWaterMaterialList();
    unsigned long theTriangles = 0;
    for (std::map<LayerKey, Layer>::iterator i = this->mLayers.begin(); i != this->mLayers.end(); ++i) {
        const Layer& theLayer = i->second;
        if ((i->first.mGroup == 3) != inWater || !theLayer.mBuffer)
            continue;
        if (inWater && i->first.mWater >= theWater.size())
            continue;
        bool theSet = false;
        unsigned long theFirst = 0, theEnd = 0;
        for (size_t c = 0; c <= theLayer.mSlots.size(); c++) {
            bool theTaken = c < theLayer.mSlots.size() && sSeen[c] && theLayer.mSlots[c].mRoom;
            if (theTaken && theEnd > theFirst && theLayer.mSlots[c].mFirst == theEnd) {
                theEnd += theLayer.mSlots[c].mRoom;   // (side by side: one draw)
                theTriangles += theLayer.mSlots[c].mCount / 3;
                continue;
            }
            if (theEnd > theFirst) {
                if (!theSet) {
                    this->SetState(inDevice, inMesh, theLayer.mMode);
                    inRasterizer.SetTexture(inWater ? theWater[i->first.mWater].mTexture : i->first.mTexture,
                                            inScreen);
                    theSet = true;
                }
                while (inDevice->DrawPrimitiveVB(GXPT_TRIANGLELIST, theLayer.mBuffer, theFirst, theEnd - theFirst,
                                                 0) == GXERR_WASSTILLDRAWING)
                    PlatSleep(0);
            }
            theFirst = theEnd = 0;
            if (theTaken) {
                theFirst = theLayer.mSlots[c].mFirst;
                theEnd = theFirst + theLayer.mSlots[c].mRoom;
                theTriangles += theLayer.mSlots[c].mCount / 3;
            }
        }
    }
    return theTriangles;
}

unsigned long DX7Ground::DrawTerrain(DX7Rasterizer& inRasterizer, GXDirectDraw* inDirect3D, GXDevice* inDevice,
                                     GETerrainMesh& inMesh, unsigned long inScreen, float inWaveTime,
                                     float inWaveWater, float inWaveSeabed)
{
    if (inDirect3D != this->mDirect3D) {   // (another device: its buffers are another's)
        this->Clear();
        this->mDirect3D = inDirect3D;
    }
    this->mWaveTime = inWaveTime;
    this->mWaveWater = inWaveWater;
    this->mWaveSeabed = inWaveSeabed;
    this->Update(inDevice, inMesh);
    this->UpdateVisibility(inDevice, inMesh);
    unsigned long theTriangles = 0;
    // the skirt first: the original's material of no texture, whose address is the lowest
    float theViewProjection[16];
    ViewProjection(inDevice, theViewProjection);
    if (this->mSkirt.mBuffer && IsInView(theViewProjection, this->mSkirt.mMinimum, this->mSkirt.mMaximum)) {
        this->SetState(inDevice, inMesh, GXGROUND_NONE);
        inRasterizer.SetTexture(NULL, inScreen);
        while (inDevice->DrawPrimitiveVB(GXPT_TRIANGLELIST, this->mSkirt.mBuffer, 0, this->mSkirt.mCount, 0) ==
               GXERR_WASSTILLDRAWING)
            PlatSleep(0);
        theTriangles += this->mSkirt.mCount / 3;
    }
    theTriangles += this->DrawLayers(inRasterizer, inDevice, inMesh, inScreen, false, false);
    // the terrain the water mirrors from out of the view, while water is in view (the hills beyond the view's far
    // edge are what a lake near it shows)
    bool theWaterSeen = false;
    for (size_t c = 0; sReflecting && !theWaterSeen && c < this->mChunks.size(); c++) {
        const Chunk& theChunk = this->mChunks[c];
        theWaterSeen =
            theChunk.mHasWater && IsInView(theViewProjection, theChunk.mWaterMinimum, theChunk.mWaterMaximum);
    }
    if (theWaterSeen) {
        GXSetEffect(GXEFFECT_CASTER, 2);
        this->DrawLayers(inRasterizer, inDevice, inMesh, inScreen, false, true);
        GXSetEffect(GXEFFECT_CASTER, 0);
    }
    this->SetState(inDevice, inMesh, GXGROUND_NONE);
    return theTriangles;
}

unsigned long DX7Ground::DrawWater(DX7Rasterizer& inRasterizer, GXDevice* inDevice, GETerrainMesh& inMesh,
                                   unsigned long inScreen, float inWaveTime, float inWaveWater, float inWaveSeabed)
{
    if (&inMesh != this->mMesh)
        return 0;   // (the terrain, drawn first, builds the chunks)
    this->mWaveTime = inWaveTime;
    this->mWaveWater = inWaveWater;
    this->mWaveSeabed = inWaveSeabed;
    unsigned long theTriangles = this->DrawLayers(inRasterizer, inDevice, inMesh, inScreen, true, false);
    this->SetState(inDevice, inMesh, GXGROUND_NONE);
    return theTriangles;
}

void DX7Ground::SetReflecting(bool inOn)
{
    sReflecting = inOn;
}
