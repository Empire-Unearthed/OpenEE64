// C:\EEX\Low-Level Engine\Graphics Engine\GETerrainMesh.h (RECONSTRUCTION). The diamond-shaped terrain height field,
// its tile/point rows and the per-frame visible polygon lists. GETerrainMesh.cpp (0x10026fde..0x10032ae2) holds the
// out-of-line members; the inline members below are emitted first by GEBoundingBox.cpp (0x100125b7..0x10012ae4, in
// declaration order), with the implicit copy ctor (0x12ae4) and operator= (0x12e85) after them. Offsets are proven
// by those bodies, the ctor (0x273c9) and the dtor (0x2766d); member names are provisional unless an export names
// them. Requires lle/LowLevelEngine.h, GE3DPoint.h, GEVector.h, GEColor.h, GETextureCoordinate.h, GE3DPlane.h.
#ifndef LLE_GETERRAINMESH_H
#define LLE_GETERRAINMESH_H

// port: the visible area's point arrays, 101 x 101 in the original (enough for its closest-to-farthest zoom in its
// 4:3 view); larger for a view that shows more tiles (a wide window, the Hor+ field of view, a smaller HUD; upstream:
// its farther zoom-out). UpdateVisibleTerrain keeps the view inside them.
#define GETM_VISIBLE_POINTS 257
// port: the visible area's polygon arrays, 12000 terrain and 5000 water polygons in the original (enough for the tiles
// its view showed, fewer than its point arrays could hold); larger as the point arrays' area is. UpdateVisibleTerrain
// keeps the view inside them.
#define GETM_TERRAIN_POLYGONS 80000
#define GETM_WATER_POLYGONS 33000

#include <atomic>
#include <map>
#include <vector>
#include <utility>
#include "lle/GETerrainMeshFlags.h"

class FSFile;
class GE3DLine;
class GETexture;
class GETextureSet;
class GETransformation;
class GEViewport;
class U2DFractal;
struct PlatMutex;
template <class T> class U2DPoint;

class LLE_API GETerrainMesh {               // sizeof 0x1955b0
public:
    // One map vertex: height, quantized normal, colour table index. sizeof 0xc
    struct GETMPoint {
        GETMPoint() : mZ(0.0f), mNormal(NULL), mColorTableIndex(0) {}

        float mZ;                           // +0x00
        GEVector* mNormal;                  // +0x04
        unsigned char mColorTableIndex;     // +0x08
    };

    // One map tile. mWaterInfo: bit 0 water, bits 1..4 shoreline directions, bit 7 space. sizeof 4
    struct GETMTile {
        GETMTile() : mReferenceCount(0), mTextureSetID(0), mWaterInfo(0) {}

        unsigned short mReferenceCount;     // +0x00
        unsigned char mTextureSetID;        // +0x02
        unsigned char mWaterInfo;           // +0x03
    };

    // A projected vertex the rasterizer fills in (TransformToCamera). sizeof 0x24 (Art of Conquest: 0x28)
    struct GETMRenderVertex {
        GE3DPoint mPoint;                   // +0x00
        GEColor mColor;                     // +0x0c
        float mVisibility;                  // +0x18 fog of war (UpdateFogOfWar)
        float mFog;                         // +0x1c
        unsigned long mClipFlags;           // +0x20
        float* mLinkedVisibility;           // DEVIATION (AoC as a mod): AoC's member, unused by the base game. +0x24 cliff vertices: the terrain vertex whose mVisibility they copy
    };

    // A visible triangle. sizeof 0x30
    struct GETMPolygon {
        GETMRenderVertex* mVertices[3];     // +0x00
        float mAlpha[3];                    // +0x0c
        GETextureCoordinate mUV[3];         // +0x18
    };

    // A tile's four corners, in the order the Add*Polys members index them. sizeof 0x40
    struct GETMQuad {
        GETMRenderVertex* mVertices[4];     // +0x00
        float mAlpha[4];                    // +0x10
        GETextureCoordinate mUV[4];         // +0x20
    };

    // The polygons drawn with one texture this frame. sizeof 0x34
    struct GETMMaterial {
        GETMMaterial() { this->mTexture = NULL; }
        ~GETMMaterial() { this->mPolygons.clear(); }

        GETexture* mTexture;                // +0x00
        std::vector<GETMPolygon*> mPolygons;           // +0x04
        // +0x14/+0x24: resized to polygon count + 2; NULL-terminated polygon lists whose last element holds the
        // polygon count. DX7HRDisplay.dll's DrawWater (0x10006f40) passes both to DrawTerrainMaterial
        // (?DrawTerrainMaterial@DX7Rasterizer@@MAEJPAVGEViewport@@AAV?$vector@PAUGETMPolygon@GETerrainMesh@@...),
        // after turning D3D clipping off for +0x14 and on for +0x24. Names are provisional.
        std::vector<GETMPolygon*> mIndices;            // +0x14
        std::vector<GETMPolygon*> mStripIndices;       // +0x24
    };

    // DEVIATION: not in the original. One texture laid on a tile (GetTilePasses): its opacity and texture coordinates at
    // the tile's corners, in GETMQuad's order (far, left, near, right)
    struct GETMTilePass {
        GETexture* mTexture;
        float mAlpha[4];
        GETextureCoordinate mUV[4];
    };

    // DEVIATION: not in the original. A triangle a tile has besides its textures (GetTileFaces): in world space, each
    // corner with its normal, colour, opacity and texture coordinate. A ground face is lit and darkened by the fog of
    // war as the ground is; a fog face is black, as opaque as its corners are unexplored. A face drawn first goes before
    // every texture of the ground (a space map's cliff faces, its materials 1 to 8)
    enum { kFaceGround = 0, kFaceFog = 1 };
    struct GETMTileFace {
        GETexture* mTexture;                // NULL for a fog face
        unsigned long mKind;
        bool mDrawnFirst;
        float mPoint[3][3];
        float mNormal[3][3];
        GEColor mColor[3];
        float mAlpha[3];
        GETextureCoordinate mUV[3];
    };
    enum { kMaximumTileFaces = 6 };

    GETerrainMesh();
    virtual ~GETerrainMesh();

    void ComputeShorelines(unsigned long inX, unsigned long inY);
    void ComputeVertexNormal(unsigned long inX, unsigned long inY);
    void CreateFlatMesh(long inWidth, long inHeight);
    void DereferenceTile(unsigned long inX, unsigned long inY)
    {
        this->GetTile(inX, inY)->mReferenceCount--;
        this->NoteSightChanged();   // DEVIATION (speed): GetSightSerial
    }
    const GE3DPlane& GetBackPlane() const { return this->mBackPlane; }
    void GetClosestTile(const GE3DLine& inLine, long& outX, long& outY) const;
    void GetClosestTile(const GE3DPoint& inPoint, long& outX, long& outY) const;
    unsigned char GetColorTableIndex(unsigned long inX, unsigned long inY) const
        { return this->mPointRows[inY].mPoints[inX - this->mPointRows[inY].mStart].mColorTableIndex; }
    std::vector<GETMRenderVertex*>& GetEdgeRenderVertices() { return this->mEdgeRenderVertices; }
    std::vector<GE3DPoint>& GetEdgeWorldPoints() { return this->mEdgeWorldPoints; }
    // DEVIATION (AoC as a mod): Art of Conquest's members, in both games (only Art of Conquest's code fills the cliff
    // vertices)
    std::vector<GETMRenderVertex*>& GetCliffRenderVertices();
    std::vector<GE3DPoint>& GetCliffWorldPoints();
    const GE3DPlane& GetFrontPlane() const { return this->mFrontPlane; }
    unsigned long GetGlobalWaterSetID() const { return this->mGlobalWaterSetID; }
    bool GetIsValidPoint(unsigned long inX, unsigned long inY) const
        { return inY < this->mPointRowCount && inX - this->mPointRows[inY].mStart < this->mPointRows[inY].mCount; }
    bool GetIsValidTile(unsigned long inX, unsigned long inY) const
        { return inY < this->mTileRowCount && inX - this->mTileRows[inY].mStart < this->mTileRows[inY].mCount; }
    // DEVIATION (AoC as a mod): any bit of the water info but the space bit, as Art of Conquest asks it (0x10012681)
    bool GetIsWaterTile(unsigned long inX, unsigned long inY) const   // row reference: ComputeShorelines 0x10038e18
    {
        GETMTileRow& theRow = this->mTileRows[inY];
        return (theRow.mTiles[inX - theRow.mStart].mWaterInfo & kWaterInfoWaterMask) != 0;
    }
    // DEVIATION (AoC as a mod): Art of Conquest's member, in both games (0x100126a9): the map has space tiles
    bool GetIsSpaceMap() const { return this->mSpaceTileCount > 0; }
    bool GetIsSpaceTile(unsigned long inX, unsigned long inY) const;
    bool GetIsEdgeTile(long inX, long inY) const
    {
        return inX + inY == this->mLeftEdge || inY - inX == this->mTopEdge || inX + inY == this->mRightEdge ||
               inX - inY == this->mBottomEdge;
    }
    bool GetIsLeftEdgeTile(long inX, long inY) const { return inX + inY == this->mLeftEdge; }
    bool GetIsTopEdgeTile(long inX, long inY) const { return inY - inX == this->mTopEdge; }
    bool GetIsRightEdgeTile(long inX, long inY) const { return inX + inY == this->mRightEdge; }
    bool GetIsBottomEdgeTile(long inX, long inY) const { return inX - inY == this->mBottomEdge; }
    const GE3DPlane& GetLeftPlane() const { return this->mLeftPlane; }
    float GetMaximumZ() const { return this->mMaximumZ; }
    void GetMeshNormal(float inX, float inY, GEVector& outNormal) const;
    double GetMeshZ(float inX, float inY) const;   // port: unrounded, as the original returns it (GETerrainMesh.cpp)
    float GetMinimumZ() const { return this->mMinimumZ; }
    unsigned long GetNumVisibleTiles() const { return this->mNumVisibleTiles; }
    unsigned long GetNumVisibleUnitTiles() const { return this->mNumVisibleTiles; }
    unsigned long GetNumVisibleTileRows() const { return this->mVisibleTileRows.size(); }
    GETextureSet* GetRegisteredTextureSet(unsigned long inID) const { return this->mRegisteredTextureSets[inID]; }
    const GE3DPlane& GetRightPlane() const { return this->mRightPlane; }
    unsigned long GetTerrainMaterialCount() const { return this->mTerrainMaterialList.size(); }
    std::vector<GETMMaterial>& GetTerrainMaterialList() { return this->mTerrainMaterialList; }
    std::map<GETexture*, unsigned long>& GetTerrainMaterialMap() { return this->mTerrainMaterialMap; }
    bool (&GetTerrainPointVisibilityArray())[GETM_VISIBLE_POINTS][GETM_VISIBLE_POINTS] { return this->mTerrainPointVisibility; }
    GETMRenderVertex (&GetTerrainRenderVertexArray())[GETM_VISIBLE_POINTS][GETM_VISIBLE_POINTS] { return this->mTerrainRenderVertices; }
    void GetTerrainVisibleBottomLeftIndices(unsigned long& outX, unsigned long& outY) const
    {
        outX = this->mVisibleBottomLeftX;
        outY = this->mVisibleBottomLeftY;
    }
    void GetTerrainVisibleTileDimensions(unsigned long& outWidth, unsigned long& outHeight) const
    {
        outWidth = this->mVisibleTileWidth;
        outHeight = this->mVisibleTileHeight;
    }
    unsigned long GetTextureSetID(unsigned long inX, unsigned long inY) const
        { return this->mTileRows[inY].mTiles[inX - this->mTileRows[inY].mStart].mTextureSetID; }
    void GetTileRowsInVolume(const std::vector<GE3DPoint>& inVolume,
                             std::vector<std::pair<long, std::pair<long, long> > >& outRows,
                             U2DPoint<long>& outMinimum, U2DPoint<long>& outMaximum);
    const GEColor& GetVertexColor(unsigned long inX, unsigned long inY) const
        { return this->mColorTable[this->mPointRows[inY].mPoints[inX - this->mPointRows[inY].mStart].mColorTableIndex]; }
    GEVector* GetVertexNormal(unsigned long inX, unsigned long inY) const
        { return this->mPointRows[inY].mPoints[inX - this->mPointRows[inY].mStart].mNormal; }
    unsigned long GetVisiblePolyCount() const { return this->mVisiblePolyCount; }
    void GetVisibleTileRow(unsigned long inIndex, long& outY, long& outStartX, long& outEndX) const
    {
        outY = this->mVisibleTileRows[inIndex].first;
        outStartX = this->mVisibleTileRows[inIndex].second.first;
        outEndX = this->mVisibleTileRows[inIndex].second.second;
    }
    // the share of the visible tiles that are space (UpdateFogOfWar computes it)
    // DEVIATION (AoC as a mod): Art of Conquest's, in both games; inline, as the original had it (Art of Conquest's
    // text named it an inline member; its build defined it out of line)
    float GetVisibleSpaceTilePercentage() const { return this->mVisibleSpaceTilePercentage; }
    float GetVisibleWaterTilePercentage() const { return this->mVisibleWaterTilePercentage; }
    const GEColor& GetWaterColor(unsigned long inX, unsigned long inY) const { return this->mWaterColor; }
    unsigned char GetWaterInfo(unsigned long inX, unsigned long inY) const
        { return this->mTileRows[inY].mTiles[inX - this->mTileRows[inY].mStart].mWaterInfo; }
    // DEVIATION (AoC as a mod): out of line (inline in Empire Earth: 0x1000651c, 0x1000a23c), so that they can be
    // marked: the two games return different lists, and the exe's terrain drawing reads the one the mesh fills
    unsigned long GetWaterMaterialCount() const;
    std::vector<GETMMaterial>& GetWaterMaterialList();
    bool (&GetWaterPointVisibilityArray())[GETM_VISIBLE_POINTS][GETM_VISIBLE_POINTS] { return this->mWaterPointVisibility; }
    GETMRenderVertex (&GetWaterRenderVertexArray())[GETM_VISIBLE_POINTS][GETM_VISIBLE_POINTS] { return this->mWaterRenderVertices; }
    // through a row reference: the Generate*EdgePolygons loops (0x10027f81..) add the strength-reduced row offset
    // to mPointRows, not the reverse
    float GetZ(unsigned long inX, unsigned long inY) const
    {
        GETMPointRow& theRow = this->mPointRows[inY];
        return theRow.mPoints[inX - theRow.mStart].mZ;
    }
    bool Intersects(const GE3DLine& inLine, float& outDistance) const;
    long Load(unsigned long inMajorVersion, unsigned long inMinorVersion, FSFile& inFile);
    // row and tile references: the GetTile form is never inlined by the exe (EEPPlayerEvent::Activate 0x16e3c3
    // expands it)
    void ReferenceTile(unsigned long inX, unsigned long inY)
    {
        GETMTileRow& theRow = this->mTileRows[inY];
        GETMTile& theTile = theRow.mTiles[inX - theRow.mStart];
        if (theTile.mReferenceCount > 0)
            theTile.mReferenceCount++;
        else
            theTile.mReferenceCount = 2;
        this->NoteSightChanged();   // DEVIATION (speed): GetSightSerial
    }
    long RegisterColorSet(std::vector<unsigned long>& inColorSet, unsigned long& outID);
    long RegisterTextureSet(GETextureSet* inTextureSet, unsigned long& outID);
    long Save(FSFile& inFile) const;
    void SetColorFromColorTableIndex(unsigned long inX, unsigned long inY, unsigned char inIndex);
    void SetColorSet(unsigned long inX, unsigned long inY, unsigned long inColorSetID);
    void SetColorTable(std::vector<GEColor>& inColorTable);
    void SetGlobalWaterState(unsigned long inWaterSetID, unsigned long inColorSetID, unsigned long inAnimationPeriod,
                             float inTextureScale);
    void SetIsSpace(unsigned long inX, unsigned long inY, bool inIsSpace);   // DEVIATION (AoC as a mod): in both games
    // DEVIATION (AoC as a mod): the space bit kept, and nothing done on a space map, as Art of Conquest (0x10012959)
    void SetIsWater(unsigned long inX, unsigned long inY, bool inIsWater)
    {
        // port: "<= 0" on the unsigned count is Art of Conquest's text, kept as it is (it tests "== 0")
        if (this->mSpaceTileCount <= 0) {
            GETMTile* theTile = this->GetTile(inX, inY);
            theTile->mWaterInfo &= kWaterInfoSpace;
            if (inIsWater)
                theTile->mWaterInfo |= kWaterInfoWater;
            this->NoteChanged(inX, inY);   // DEVIATION: the change journal (TakeChanges)
        }
    }
    // DEVIATION (AoC as a mod): Art of Conquest's two inline members (0x10012996, 0x100129af), in both games: the
    // space cliff and shoreline textures (mSpaceCliffTextures, in both games); no base text calls them
    unsigned int NumSpaceCliffTextures() { return this->mSpaceCliffTextures.size(); }
    void SetSpaceCliffTextures(std::vector<GETexture*>& inTextures)
    {
        this->mSpaceCliffTextures = inTextures;
        this->NoteChangedAll();   // DEVIATION: the change journal (TakeChanges)
    }
    void SetTextureSet(unsigned long inX, unsigned long inY, unsigned long inTextureSetID)
    {
        this->GetTile(inX, inY)->mTextureSetID = (unsigned char)inTextureSetID;
        this->NoteChanged(inX, inY);   // DEVIATION: the change journal (TakeChanges)
    }
    void SetTileReferenceCount(unsigned long inX, unsigned long inY, unsigned long inCount)
    {
        this->GetTile(inX, inY)->mReferenceCount = (unsigned short)inCount;
        this->NoteSightChanged();   // DEVIATION (speed): GetSightSerial
    }
    void SetVisibleWaterTilePercentage(float inPercentage) { this->mVisibleWaterTilePercentage = inPercentage; }
    void SetWaterColorSet(unsigned long inX, unsigned long inY);
    // DEVIATION (AoC as a mod): the space bit kept, as Art of Conquest (0x10012a17)
    void SetWaterInfo(unsigned long inX, unsigned long inY, unsigned char inWaterInfo)
    {
        GETMTile* theTile = this->GetTile(inX, inY);
        theTile->mWaterInfo = (theTile->mWaterInfo & kWaterInfoSpace) | inWaterInfo;
        this->NoteChanged(inX, inY);   // DEVIATION: the change journal (TakeChanges)
    }
    void SetZ(unsigned long inX, unsigned long inY, float inZ)
    {
        this->mPointRows[inY].mPoints[inX - this->mPointRows[inY].mStart].mZ = inZ;
        this->mMinimumZ = min(this->mMinimumZ, inZ);
        this->mMaximumZ = max(this->mMaximumZ, inZ);
        this->NoteChanged(inX, inY);   // DEVIATION: the change journal (TakeChanges)
    }
    void UpdateFogOfWar(bool inVisible);
    // DEVIATION: not in the original. The textures a tile is drawn with, in the order UpdateVisibleTerrain lays them
    // (it calls it): the passes, at most 5; their count. A terrain kept on the GPU builds its tiles with it
    unsigned long GetTilePasses(long inX, long inY, GETMTilePass (&outPasses)[5]);
    // DEVIATION: not in the original. The triangles a tile has besides its textures (GETMTileFace), as
    // UpdateVisibleTerrain lays them; their count. Empire Earth's tiles have none (Art of Conquest's space tiles do)
    unsigned long GetTileFaces(long inX, long inY, GETMTileFace (&outFaces)[kMaximumTileFaces]);
    // DEVIATION: not in the original. What of the ground changed since the last call (the one who keeps a copy of the
    // ground asks, a terrain kept on the GPU): the points whose height, normal, colour, texture or water changed, as
    // (y << 16) | x; true when all of it may have (a new map, a new colour table or water)
    bool TakeChanges(std::vector<unsigned long>& outPoints);
    // DEVIATION: not in the original. Counts the changes noted (each point's, and each of all of it): what was worked
    // out from the ground is good while it stays (the render lists' trees' heights)
    unsigned long GetChangeSerial() const { return this->mChangeSerial; }
    // DEVIATION (speed): not in the original. Counts the changes of the tiles' sight counts (ReferenceTile,
    // DereferenceTile, SetTileReferenceCount): what was worked out from them is good while it stays (the fog of war:
    // UpdateFogOfWar, a terrain kept on the GPU). Read it before the counts: a change after the read moves it on
    unsigned long GetSightSerial() const
    {
        unsigned long theSerial = this->mSightSerial;
        std::atomic_thread_fence(std::memory_order_acquire);
        return theSerial;
    }
    // DEVIATION: not in the original. The tile rows' count; a row's first tile and tile count; the sight counts of a
    // row's tiles from its first (0 unexplored, 1 explored, more in sight), 4 bytes apart (the first two of a GETMTile)
    unsigned long GetTileRowCount() const { return this->mTileRowCount; }
    void GetTileRow(unsigned long inY, unsigned long& outStart, unsigned long& outCount) const
    {
        outStart = this->mTileRows[inY].mStart;
        outCount = this->mTileRows[inY].mCount;
    }
    const unsigned short* GetTileReferenceCounts(unsigned long inY) const
        { return &this->mTileRows[inY].mTiles[0].mReferenceCount; }
    static_assert(sizeof(GETMTile) == 4, "GetTileReferenceCounts' readers step 4 bytes a tile");
    // DEVIATION: not in the original. A tile's water texture (an index of the water materials), and whether the last
    // fog of war had all of the map seen
    unsigned long GetWaterTextureIndex(unsigned long inX, unsigned long inY) const
        { return this->mWaterTextureIndices[inX % 33][inY % 33]; }
    bool GetIsAllVisible() const { return this->mFogAllVisible; }
    // DEVIATION: not in the original. Whether UpdateVisibleTerrain builds the visible polygons (the materials' and the
    // water's lists and the edge skirts): not while a renderer keeps the terrain itself (dx7/DX7Ground.h), which says
    // so; the visible tile rows and points are made either way (the units, the highlights and the grid read them)
    bool GetPolygonsWanted() const { return this->mPolygonsWanted; }
    void SetPolygonsWanted(bool inWanted) { this->mPolygonsWanted = inWanted; }
    void UpdateVisibleTerrain(const GETransformation& inCamera, GEViewport& inViewport, unsigned long inWidth,
                              unsigned long inHeight, unsigned long inScreen, bool inOrthographic);
    void UpdateWaterAnimation();

    // A row of points (start x, count, points). sizeof 0xc
    struct LLE_API GETMPointRow {
        GETMPointRow()
        {
            this->mPoints = NULL;
            this->mStart = 0;
            this->mCount = 0;
        }
        ~GETMPointRow() { this->DeallocateInternalData(); }
        void DeallocateInternalData();
        void Initialize(unsigned long inStart, unsigned long inEnd, GEVector* inNormal);

        unsigned long mStart;               // +0x00
        unsigned long mCount;               // +0x04
        GETMPoint* mPoints;                 // +0x08
    };

    // A row of tiles (start x, count, tiles). sizeof 0xc
    struct LLE_API GETMTileRow {
        GETMTileRow()
        {
            this->mTiles = NULL;
            this->mStart = 0;
            this->mCount = 0;
        }
        ~GETMTileRow() { this->DeallocateInternalData(); }
        void DeallocateInternalData();
        void Initialize(unsigned long inStart, unsigned long inEnd);

        unsigned long mStart;               // +0x00
        unsigned long mCount;               // +0x04
        GETMTile* mTiles;                   // +0x08
    };

private:
    void AddCliffPolys(GETMPolygon*& ioPolygon, int inX, int inY, const float* inHeights, unsigned long inMaterial);
    void AddDenormalizedPointToList(const GEViewport& inViewport, GE3DPoint& inPoint,
                                    std::vector<U2DPoint<float> >& outPoints, bool inOrthographic);
    void AddTilePolys(int inX, int inY, GETMQuad& inQuad, GETMPolygon*& ioPolygon, unsigned long inMaterial);
    void AddWaterPolys(int inX, int inY, GETMQuad& inQuad, GETMPolygon*& ioPolygon, unsigned long inMaterial);
    void CreateNewEdgeVertex(long inX, long inY, float inZ);
    void DefineNewEdgePolygon(unsigned long inBase, unsigned long inVertex0, unsigned long inVertex1, unsigned long inVertex2,
                              GETMPolygon*& ioPolygon);
    bool DoesLineIntersectTile(const GE3DLine& inLine, unsigned long inX, unsigned long inY,
                               float& outDistance) const;
    void GenerateBackEdgePolygons(const GEViewport& inViewport, U2DPoint<long> (&ioEdge)[2],
                                  GETMPolygon*& ioPolygon, unsigned long& ioVertexBase);
    void GenerateCornerBackLeftPolygons(const GEViewport& inViewport, U2DPoint<long> (&inEdgeA)[2], bool inHasEdgeA,
                                        U2DPoint<long> (&inEdgeB)[2], bool inHasEdgeB, GETMPolygon*& ioPolygon,
                                        unsigned long& ioVertexBase);
    void GenerateCornerBackRightPolygons(const GEViewport& inViewport, U2DPoint<long> (&inEdgeA)[2],
                                         bool inHasEdgeA, U2DPoint<long> (&inEdgeB)[2], bool inHasEdgeB,
                                         GETMPolygon*& ioPolygon, unsigned long& ioVertexBase);
    void GenerateCornerFrontLeftPolygons(const GEViewport& inViewport, U2DPoint<long> (&inEdgeA)[2],
                                         bool inHasEdgeA, U2DPoint<long> (&inEdgeB)[2], bool inHasEdgeB,
                                         GETMPolygon*& ioPolygon, unsigned long& ioVertexBase);
    void GenerateCornerFrontRightPolygons(const GEViewport& inViewport, U2DPoint<long> (&inEdgeA)[2],
                                          bool inHasEdgeA, U2DPoint<long> (&inEdgeB)[2], bool inHasEdgeB,
                                          GETMPolygon*& ioPolygon, unsigned long& ioVertexBase);
    void GenerateFrontEdgePolygons(const GEViewport& inViewport, U2DPoint<long> (&ioEdge)[2],
                                   GETMPolygon*& ioPolygon, unsigned long& ioVertexBase);
    void GenerateLeftEdgePolygons(const GEViewport& inViewport, U2DPoint<long> (&ioEdge)[2],
                                  GETMPolygon*& ioPolygon, unsigned long& ioVertexBase);
    void GenerateRightEdgePolygons(const GEViewport& inViewport, U2DPoint<long> (&ioEdge)[2],
                                   GETMPolygon*& ioPolygon, unsigned long& ioVertexBase);
    GETMTile* GetTile(unsigned long inX, unsigned long inY)
        { return &this->mTileRows[inY].mTiles[inX - this->mTileRows[inY].mStart]; }
    void InitializePlanes();

    std::map<GETexture*, unsigned long> mTerrainMaterialMap;          // +0x04 texture -> mTerrainMaterialList index
    std::vector<GETMMaterial> mTerrainMaterialList;                   // +0x10
    std::vector<std::pair<long, std::pair<long, long> > > mVisibleTileRows;   // +0x20 (y, (first x, last x))
    // +0x30 one per water texture frame; the only water list here (GetWaterMaterialList), Art of Conquest draws
    // from a copy of it
    std::vector<GETMMaterial> mWaterAnimationMaterialList;
    std::map<GETexture*, unsigned long> mWaterMaterialMap; // DEVIATION (AoC as a mod): AoC's member, unused by the base game. +0x40
    std::vector<GETMMaterial> mWaterMaterialList; // DEVIATION (AoC as a mod): AoC's member, unused by the base game. +0x4c
    std::vector<GETextureSet*> mRegisteredTextureSets;                // +0x5c
    std::vector<std::vector<unsigned long> > mRegisteredColorSets;    // +0x6c
    std::vector<GETMRenderVertex*> mEdgeRenderVertices;               // +0x7c
    std::vector<GE3DPoint> mEdgeWorldPoints;                          // +0x8c
    std::vector<GETMRenderVertex*> mCliffRenderVertices; // DEVIATION (AoC as a mod): AoC's member, unused by the base game. +0x9c
    std::vector<GE3DPoint> mCliffWorldPoints; // DEVIATION (AoC as a mod): AoC's member, unused by the base game. +0xac
    GEColor mWaterColor;                    // +0xbc
    GEColor mColorTable[256];               // +0xc8
    GE3DPlane mFrontPlane;                  // +0xcc8
    GE3DPlane mBackPlane;                   // +0xce0
    GE3DPlane mLeftPlane;                   // +0xcf8
    GE3DPlane mRightPlane;                  // +0xd10
    GETMPolygon mTerrainPolygons[GETM_TERRAIN_POLYGONS];   // +0xd28
    GETMRenderVertex mTerrainRenderVertices[GETM_VISIBLE_POINTS][GETM_VISIBLE_POINTS];   // +0x8d728
    GETMPolygon mWaterPolygons[GETM_WATER_POLYGONS];       // +0xf1110
    GETMRenderVertex mWaterRenderVertices[GETM_VISIBLE_POINTS][GETM_VISIBLE_POINTS];     // +0x12ba90
    U2DFractal* mFractal;                   // +0x18f478 colour-set variation
    GETMPointRow* mPointRows;               // +0x18f47c
    GETMTileRow* mTileRows;                 // +0x18f480
    // DEVIATION (AoC as a mod): AoC's member, in both games; the base game's data has no space tile
    unsigned long mSpaceTileCount;          // +0x18f484
    float mWaterTextureScale;               // +0x18f488 1 / SetGlobalWaterState's scale
    float mVisibleWaterTilePercentage;      // +0x18f48c
    // DEVIATION (AoC as a mod): AoC's member, in both games; written 0.0f by UpdateFogOfWar, read by no base code
    float mVisibleSpaceTilePercentage;      // +0x18f490
    float mMinimumZ;                        // +0x18f494
    float mMaximumZ;                        // +0x18f498
    long mPlayableWidth;                    // +0x18f49c
    long mPlayableHeight;                   // +0x18f4a0
    long mLeftEdge;                         // +0x18f4a4 x + y on the left edge
    long mTopEdge;                          // +0x18f4a8 y - x on the top edge
    long mRightEdge;                        // +0x18f4ac x + y on the right edge
    long mBottomEdge;                       // +0x18f4b0 x - y on the bottom edge
    unsigned long mWaterTextureIndices[33][33];   // +0x18f4b4
    unsigned long mVisibleTileWidth;        // +0x1905b8
    unsigned long mVisibleTileHeight;       // +0x1905bc
    unsigned long mVisibleBottomLeftX;      // +0x1905c0
    unsigned long mVisibleBottomLeftY;      // +0x1905c4
    unsigned long mWaterAnimationFrame;     // +0x1905c8
    unsigned long mGlobalWaterSetID;        // +0x1905cc
    unsigned long mWaterColorSetID;         // +0x1905d0
    unsigned long mWaterAnimationPeriod;    // +0x1905d4
    unsigned long mPointRowCount;           // +0x1905d8
    unsigned long mTileRowCount;            // +0x1905dc
    unsigned long mVisiblePolyCount;        // +0x1905e0
    unsigned long mNumVisibleTiles;         // +0x1905e4
    unsigned long mFractalSeed;             // +0x1905e8
    bool mTerrainPointVisibility[GETM_VISIBLE_POINTS][GETM_VISIBLE_POINTS];  // +0x1905ec
    bool mWaterPointVisibility[GETM_VISIBLE_POINTS][GETM_VISIBLE_POINTS];    // +0x192dc5
    std::vector<GETexture*> mSpaceCliffTextures; // DEVIATION (AoC as a mod): AoC's member, unused by the base game. +0x1955a0
    // DEVIATION: not in the original. The change journal (TakeChanges): the points changed since it was last taken, or
    // all of the ground; the simulation's thread writes it (a building levels its ground), the renderer's takes it
    void NoteChanged(unsigned long inX, unsigned long inY);
    void NoteChangedAll();
    PlatMutex* mChangeLock;
    std::vector<unsigned long> mChangedPoints;
    bool mChangedAll;
    unsigned long mChangeSerial;            // (GetChangeSerial)
    // DEVIATION (speed): not in the original. The sight counts' changes (GetSightSerial; moved on after the count
    // changed), UpdateVisibleTerrain's runs, and what the last fog of war was worked out from (UpdateFogOfWar;
    // mFogAllVisible: GetIsAllVisible)
    void NoteSightChanged()
    {
        std::atomic_thread_fence(std::memory_order_release);
        this->mSightSerial = this->mSightSerial + 1;
    }
    unsigned long mSightSerial;
    unsigned long mVisibleSerial;
    bool mFogKept;
    bool mFogAllVisible;
    unsigned long mFogSightSerial;
    unsigned long mFogVisibleSerial;
    unsigned long mFogChangeSerial;
    bool mPolygonsWanted;   // DEVIATION: not in the original (GetPolygonsWanted)

    // GETerrainMesh.cpp-only visibility (scheme of GEVector.h/GEWindow.h): every class static data member a unit
    // sees takes a VC6 $E number. Exported ?sPlayableWidthID@GETerrainMesh@@0VUString@@B etc.
#ifdef LOWLEVELENGINE_EXPORTS
    static const UString sPlayableWidthID;  // 0x1010fe50
    static const UString sPlayableHeightID; // 0x1010fe38
    static const UString sTextureSetID;     // 0x1010fe28
    static const UString sWaterInfoID;      // 0x1010fe18
    static const UString sZID;              // 0x1010fe08
    static const UString sFractalSeedID;    // 0x1010fdf8
    static const UString sColorLookupID;    // 0x1010fde8
#endif
};

#endif
