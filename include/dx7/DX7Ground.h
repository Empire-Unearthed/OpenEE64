// The terrain kept on the GPU (DX7Ground.cpp; the project's own, not in the original). The original renderer rebuilds
// the visible terrain on the CPU each time the camera moves (GETerrainMesh::UpdateVisibleTerrain, DX7Rasterizer::Light,
// TransformToCamera) and copies it to the device each frame (DrawTerrainMaterial), a cost that grows with what the
// camera sees. Here the map is cut into chunks of tiles, each built once in world space (built again when its ground
// changes: GETerrainMesh::TakeChanges) into map-wide layers, a texture's triangles each, kept on the GPU; a frame draws
// a layer's chunks in view side by side in one draw, and the light, the fog of war and the ripple are done on the GPU
// (GXGROUNDSTATE). The picture is the original's: each tile's textures are GETerrainMesh::GetTilePasses, laid as
// AddTilePolys lays them, texture after texture in the original's order. Requires dx7/DX7Rasterizer.h.
#ifndef DX7_DX7GROUND_H
#define DX7_DX7GROUND_H

#include <map>
#include <vector>

class DX7Rasterizer;
class GETerrainMesh;
class GETexture;
class GXDevice;
class GXDirectDraw;
class GXVertexBuffer;
struct GXGROUNDSTATE;
struct GXVERTEX_STD_COLOR;

class DX7Ground {
public:
    DX7Ground();
    ~DX7Ground();

    // The lights the terrain is lit by (DX7Rasterizer::Light gathers them as it lights the original's vertices): the
    // ambient light, and each directional light's colour and the direction towards it
    void SetLights(const float inAmbient[3], unsigned long inCount, const float inDirections[][3],
                   const float inColors[][3]);
    // Draws the terrain (and the black skirt round the map) or the water, with the device's transforms set to world
    // space; the ripple's time and heights are the rasterizer's. Returns the triangles drawn
    unsigned long DrawTerrain(DX7Rasterizer& inRasterizer, GXDirectDraw* inDirect3D, GXDevice* inDevice,
                              GETerrainMesh& inMesh, unsigned long inScreen, float inWaveTime, float inWaveWater,
                              float inWaveSeabed);
    unsigned long DrawWater(DX7Rasterizer& inRasterizer, GXDevice* inDevice, GETerrainMesh& inMesh,
                            unsigned long inScreen, float inWaveTime, float inWaveWater, float inWaveSeabed);
    // Whether the water mirrors the world (kGECapWaterReflections, the process's as GX's effects are): while water is
    // in view, the terrain out of it whose mirror image is in it is drawn into the reflection only (GXEFFECT_CASTER 2)
    static void SetReflecting(bool inOn);

private:
    // What a layer draws, in the order the original draws its materials: its group (0 a space map's cliff faces, drawn
    // before the ground's textures; 1 the fog of war's faces; 2 the ground's textures; 3 the water, drawn apart), then
    // its texture (the lowest address first, as GETerrainMesh's materials), or its water material (an index of
    // GETerrainMesh::GetWaterMaterialList)
    struct LayerKey {
        unsigned long mGroup;
        GETexture* mTexture;
        unsigned long mWater;
        bool operator<(const LayerKey& inOther) const;
    };
    typedef std::vector<GXVERTEX_STD_COLOR> Vertices;
    // A chunk's triangles in a layer: where they are in its vertex buffer, how many vertices, and how many fit there
    // (the rest of the room is triangles of no area)
    struct Slot {
        unsigned long mFirst;
        unsigned long mCount;
        unsigned long mRoom;
    };
    // A layer: all of the map's triangles of one texture (or water material), shaded alike (a GXGROUND), in one vertex
    // buffer, chunk after chunk, so that the chunks in view side by side are one draw (all of them, zoomed out). A
    // chunk built anew takes its room again; one that outgrows it lays the layer out anew
    struct Layer {
        Layer() : mMode(0), mBuffer(NULL) {}
        unsigned long mMode;
        GXVertexBuffer* mBuffer;
        std::vector<Slot> mSlots;               // a chunk's (as mChunks)
    };
    // A chunk of 32 by 32 tiles: the bounds in world space of its terrain and of its water (none: no such triangles)
    struct Chunk {
        Chunk() : mDirty(true), mHasTerrain(false), mHasWater(false) {}
        bool mDirty;
        bool mHasTerrain;
        bool mHasWater;
        float mTerrainMinimum[3];
        float mTerrainMaximum[3];
        float mWaterMinimum[3];
        float mWaterMaximum[3];
    };
    // the black skirt round the map: its vertices and their bounds
    struct Skirt {
        Skirt() : mBuffer(NULL), mCount(0) {}
        GXVertexBuffer* mBuffer;
        unsigned long mCount;
        float mMinimum[3];
        float mMaximum[3];
    };

    void Clear();
    void Update(GXDevice* inDevice, GETerrainMesh& inMesh);
    void BuildChunk(GETerrainMesh& inMesh, size_t inChunk, std::map<LayerKey, Vertices>& outLayers);
    void BuildSkirt(GXDevice* inDevice, GETerrainMesh& inMesh);
    void PutSlot(Layer& ioLayer, size_t inChunk, const Vertices& inVertices);
    void LayOut(GXDevice* inDevice, Layer& ioLayer, std::map<size_t, Vertices>& ioNew);
    GXVertexBuffer* NewBuffer(GXDevice* inDevice, unsigned long inCount);
    void UpdateVisibility(GXDevice* inDevice, GETerrainMesh& inMesh);
    void SetState(GXDevice* inDevice, GETerrainMesh& inMesh, unsigned long inMode);
    unsigned long DrawLayers(DX7Rasterizer& inRasterizer, GXDevice* inDevice, GETerrainMesh& inMesh,
                             unsigned long inScreen, bool inWater, bool inMirrored);

    GXDirectDraw* mDirect3D;                // what makes the vertex buffers (the screen's Direct3D)
    GETerrainMesh* mMesh;                   // the mesh the chunks were built from
    long mChunksWide;
    long mChunksHigh;
    long mPointsWide;                       // one past the largest point x of any row
    std::vector<Chunk> mChunks;             // row by row
    std::map<LayerKey, Layer> mLayers;
    Skirt mSkirt;
    std::vector<GETexture*> mTextures;      // the textures the chunks draw with, referenced while they do
    std::vector<unsigned char> mVisibility; // the fog of war last given the device (GXDevice::SetGroundVisibility)
    unsigned long mVisibilityWidth;
    unsigned long mVisibilityHeight;
    unsigned long mVisibilitySightSerial;   // GETerrainMesh::GetSightSerial when it was given
    std::vector<unsigned long> mChanges;    // GETerrainMesh::TakeChanges's points
    float mWaveTime;                        // the ripple (DrawTerrain, DrawWater)
    float mWaveWater;
    float mWaveSeabed;
    float mAmbient[3];
    unsigned long mLightCount;
    float mLightDirections[8][3];
    float mLightColors[8][3];
};

#endif
