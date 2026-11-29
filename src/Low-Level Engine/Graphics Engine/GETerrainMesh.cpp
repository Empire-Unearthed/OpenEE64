// C:\EEX\Low-Level Engine\Graphics Engine\GETerrainMesh.cpp
// Unit flags (calibrated, docs/CALIBRATION.md "lle"): -O1 -G6 -MD -GR -DLOWLEVELENGINE_EXPORTS
//
// 0x10026fde..0x10032ae2: the U2D key chains (U2DPoint.h, U2DRectangle.h, U2DPolygon.h; no guard byte) and the seven
// static UString IDs (one guard byte), the row members, ctor, dtor, the members roughly alphabetical up to
// AddWaterPolys, the four edge-strip statics' init chains (0x1002c1b0), GetIsSpaceTile, UpdateVisibleTerrain,
// SetIsSpace, Load, Save, then the template COMDATs (vectors, maps, U2DPolygon<float>/U2DConvexHull<float>/
// U2DGrahamsAlgorithm<float> from lle/U2DPolygon.h, and their std::sort/unique instantiations).
// The accessors are header-inline (GEBoundingBox.cpp emits them).
// The std::sort/unique internals come from include/dinkum/algorithm; U2DPolygon<float>::Sort uses an explicit
// std::less<U2DPoint<float> > (lle/U2DPolygon.h). Still unemitted because our compile inlines them (the original's
// budget refuses them): the GETMPolygon ctor copy 0x10027635 (map ctors, GETMRenderVertex array ctors), the pair
// ctors 0x1002fe2b/0x100308a7 (GetClosestPoints) and vector<GAPoint>() 0x10030249 (U2DConvexHull::Compute).
//
// Compiler-generated for this unit (names in analysis/lle/names.txt):
// SYNTHETIC: LLE 0x10026fde
// SYNTHETIC: LLE 0x10026fe8
// SYNTHETIC: LLE 0x10026ff8
// SYNTHETIC: LLE 0x10027004
// SYNTHETIC: LLE 0x1002700e
// SYNTHETIC: LLE 0x10027018
// SYNTHETIC: LLE 0x10027028
// SYNTHETIC: LLE 0x10027034
// SYNTHETIC: LLE 0x1002703e
// SYNTHETIC: LLE 0x10027048
// SYNTHETIC: LLE 0x10027058
// SYNTHETIC: LLE 0x10027064
// SYNTHETIC: LLE 0x1002706e
// SYNTHETIC: LLE 0x10027078
// SYNTHETIC: LLE 0x10027088
// SYNTHETIC: LLE 0x10027094
// SYNTHETIC: LLE 0x1002709e
// SYNTHETIC: LLE 0x100270a8
// SYNTHETIC: LLE 0x100270b8
// SYNTHETIC: LLE 0x100270c4
// SYNTHETIC: LLE 0x100270ce
// SYNTHETIC: LLE 0x100270d8
// SYNTHETIC: LLE 0x100270e8
// SYNTHETIC: LLE 0x100270f4
// SYNTHETIC: LLE 0x100270fe
// SYNTHETIC: LLE 0x10027108
// SYNTHETIC: LLE 0x10027118
// SYNTHETIC: LLE 0x10027124
// SYNTHETIC: LLE 0x1002712e
// SYNTHETIC: LLE 0x10027138
// SYNTHETIC: LLE 0x10027148
// SYNTHETIC: LLE 0x10027154
// SYNTHETIC: LLE 0x1002716f
// SYNTHETIC: LLE 0x10027179
// SYNTHETIC: LLE 0x10027189
// SYNTHETIC: LLE 0x10027195
// SYNTHETIC: LLE 0x100271b0
// SYNTHETIC: LLE 0x100271ba
// SYNTHETIC: LLE 0x100271ca
// SYNTHETIC: LLE 0x100271d6
// SYNTHETIC: LLE 0x100271f1
// SYNTHETIC: LLE 0x100271fb
// SYNTHETIC: LLE 0x1002720b
// SYNTHETIC: LLE 0x10027217
// SYNTHETIC: LLE 0x10027232
// SYNTHETIC: LLE 0x1002723c
// SYNTHETIC: LLE 0x1002724c
// SYNTHETIC: LLE 0x10027258
// SYNTHETIC: LLE 0x10027273
// SYNTHETIC: LLE 0x1002727d
// SYNTHETIC: LLE 0x1002728d
// SYNTHETIC: LLE 0x10027299
// SYNTHETIC: LLE 0x100272b4
// SYNTHETIC: LLE 0x100272be
// SYNTHETIC: LLE 0x100272ce
// SYNTHETIC: LLE 0x100272da
// SYNTHETIC: LLE 0x10027635
// SYNTHETIC: LLE 0x1002764d
// SYNTHETIC: LLE 0x10027905
// SYNTHETIC: LLE 0x1002b1f6
// SYNTHETIC: LLE 0x1002d28e
// TEMPLATE: LLE 0x1002d7ad
// TEMPLATE: LLE 0x1002d7d9
// TEMPLATE: LLE 0x1002d804
// TEMPLATE: LLE 0x1002d818
// TEMPLATE: LLE 0x1002d844
// TEMPLATE: LLE 0x1002d87f
// TEMPLATE: LLE 0x1002d8ab
// TEMPLATE: LLE 0x1002d8e6
// TEMPLATE: LLE 0x1002d912
// TEMPLATE: LLE 0x1002d93e
// TEMPLATE: LLE 0x1002d96a
// TEMPLATE: LLE 0x1002d996
// TEMPLATE: LLE 0x1002d9c1
// TEMPLATE: LLE 0x1002d9e6
// TEMPLATE: LLE 0x1002d9f8
// TEMPLATE: LLE 0x1002da4f
// TEMPLATE: LLE 0x1002dab8
// TEMPLATE: LLE 0x1002daca
// TEMPLATE: LLE 0x1002db24
// TEMPLATE: LLE 0x1002db68
// TEMPLATE: LLE 0x1002dbb8
// TEMPLATE: LLE 0x1002dbd9
// TEMPLATE: LLE 0x1002dc4a
// TEMPLATE: LLE 0x1002dc87
// TEMPLATE: LLE 0x1002df60
// TEMPLATE: LLE 0x1002e226
// TEMPLATE: LLE 0x1002e4b7
// TEMPLATE: LLE 0x1002e765
// TEMPLATE: LLE 0x1002e797
// TEMPLATE: LLE 0x1002e7cc
// TEMPLATE: LLE 0x1002e804
// TEMPLATE: LLE 0x1002e82f
// TEMPLATE: LLE 0x1002e84a
// TEMPLATE: LLE 0x1002e931
// TEMPLATE: LLE 0x1002ef29
// TEMPLATE: LLE 0x1002f1bd
// TEMPLATE: LLE 0x1002f28d
// TEMPLATE: LLE 0x1002f318
// TEMPLATE: LLE 0x1002f37e
// TEMPLATE: LLE 0x1002f3f1
// TEMPLATE: LLE 0x1002f5ef
// TEMPLATE: LLE 0x1002f649
// TEMPLATE: LLE 0x1002f692
// TEMPLATE: LLE 0x1002f795
// TEMPLATE: LLE 0x1002f917
// TEMPLATE: LLE 0x1002f9eb
// TEMPLATE: LLE 0x1002fc0a
// TEMPLATE: LLE 0x1002fc16
// TEMPLATE: LLE 0x1002fd14
// TEMPLATE: LLE 0x1002fd20
// TEMPLATE: LLE 0x1002fd70
// TEMPLATE: LLE 0x1002fd94
// TEMPLATE: LLE 0x1002fdb1
// TEMPLATE: LLE 0x1002fddd
// TEMPLATE: LLE 0x1002fe08
// TEMPLATE: LLE 0x1002fe19
// TEMPLATE: LLE 0x1002fe2b
// TEMPLATE: LLE 0x1002fe41
// TEMPLATE: LLE 0x1002fe6c
// TEMPLATE: LLE 0x1002fe8b
// TEMPLATE: LLE 0x1002fe9e
// TEMPLATE: LLE 0x1002feb7
// TEMPLATE: LLE 0x1002fec4
// TEMPLATE: LLE 0x1002ff7a
// TEMPLATE: LLE 0x1002ffb4
// TEMPLATE: LLE 0x1002ffe4
// TEMPLATE: LLE 0x1002fff7
// TEMPLATE: LLE 0x10030022
// TEMPLATE: LLE 0x10030047
// TEMPLATE: LLE 0x10030090
// TEMPLATE: LLE 0x1003013b
// TEMPLATE: LLE 0x10030176
// TEMPLATE: LLE 0x100301d8
// TEMPLATE: LLE 0x10030249
// TEMPLATE: LLE 0x1003025f
// TEMPLATE: LLE 0x10030288
// TEMPLATE: LLE 0x100302c9
// TEMPLATE: LLE 0x100302fb
// TEMPLATE: LLE 0x1003048f
// TEMPLATE: LLE 0x100304d1
// TEMPLATE: LLE 0x10030515
// TEMPLATE: LLE 0x10030549
// TEMPLATE: LLE 0x1003057d
// TEMPLATE: LLE 0x100305cf
// TEMPLATE: LLE 0x10030621
// TEMPLATE: LLE 0x10030746
// TEMPLATE: LLE 0x1003078b
// TEMPLATE: LLE 0x10030839
// TEMPLATE: LLE 0x10030893
// TEMPLATE: LLE 0x100308a7
// TEMPLATE: LLE 0x100308c3
// TEMPLATE: LLE 0x100308e5
// TEMPLATE: LLE 0x10030908
// TEMPLATE: LLE 0x100309b3
// TEMPLATE: LLE 0x10030c50
// TEMPLATE: LLE 0x10030c9a
// TEMPLATE: LLE 0x10030cc1
// TEMPLATE: LLE 0x10030cd5
// TEMPLATE: LLE 0x10030d47
// TEMPLATE: LLE 0x10030e32
// TEMPLATE: LLE 0x10030fed
// TEMPLATE: LLE 0x100310f7
// TEMPLATE: LLE 0x10031105
// TEMPLATE: LLE 0x100311c5
// TEMPLATE: LLE 0x100311ea
// TEMPLATE: LLE 0x100312ae
// TEMPLATE: LLE 0x100312ed
// TEMPLATE: LLE 0x1003132b
// TEMPLATE: LLE 0x10031378
// TEMPLATE: LLE 0x100313a0
// TEMPLATE: LLE 0x100313ce
// TEMPLATE: LLE 0x10031405
// TEMPLATE: LLE 0x10031436
// TEMPLATE: LLE 0x10031459
// TEMPLATE: LLE 0x1003148c
// TEMPLATE: LLE 0x100314b8
// TEMPLATE: LLE 0x100314ec
// TEMPLATE: LLE 0x1003153c
// TEMPLATE: LLE 0x100315a0
// TEMPLATE: LLE 0x100315e6
// TEMPLATE: LLE 0x1003161a
// TEMPLATE: LLE 0x1003173b
// TEMPLATE: LLE 0x1003178d
// TEMPLATE: LLE 0x100317ac
// TEMPLATE: LLE 0x100317d5
// TEMPLATE: LLE 0x100318ad
// TEMPLATE: LLE 0x100318eb
// TEMPLATE: LLE 0x1003199c
// TEMPLATE: LLE 0x100319a2
// TEMPLATE: LLE 0x100319d9
// TEMPLATE: LLE 0x10031a0c
// TEMPLATE: LLE 0x10031b14
// TEMPLATE: LLE 0x10031b4c
// TEMPLATE: LLE 0x10031b8c
// TEMPLATE: LLE 0x10031bc2
// TEMPLATE: LLE 0x10031ca4
// TEMPLATE: LLE 0x10031caa
// TEMPLATE: LLE 0x10031cef
// TEMPLATE: LLE 0x10031d43
// TEMPLATE: LLE 0x10031e6a
// TEMPLATE: LLE 0x10031ebe
// TEMPLATE: LLE 0x10031f9a
// TEMPLATE: LLE 0x10031fd4
// TEMPLATE: LLE 0x10032015
// TEMPLATE: LLE 0x100321ac
// TEMPLATE: LLE 0x100321f4
// TEMPLATE: LLE 0x1003224e
// TEMPLATE: LLE 0x10032273
// TEMPLATE: LLE 0x10032298
// TEMPLATE: LLE 0x100322dd
// TEMPLATE: LLE 0x1003232b
// TEMPLATE: LLE 0x100323e6
// TEMPLATE: LLE 0x10032453
// TEMPLATE: LLE 0x10032487
// TEMPLATE: LLE 0x100324ac
// TEMPLATE: LLE 0x10032505
// TEMPLATE: LLE 0x1003252e
// TEMPLATE: LLE 0x100325b7
// TEMPLATE: LLE 0x10032622
// TEMPLATE: LLE 0x10032649
// TEMPLATE: LLE 0x10032714
// TEMPLATE: LLE 0x1003278e
// TEMPLATE: LLE 0x1003282c
// TEMPLATE: LLE 0x10032899
// TEMPLATE: LLE 0x100328fa
// TEMPLATE: LLE 0x10032941
// TEMPLATE: LLE 0x100329c3
// TEMPLATE: LLE 0x10032a2b
// TEMPLATE: LLE 0x10032a9a
#define LLE_GETERRAINMESH_CPP
#include <windows.h>
#include <stdint.h>
#include <float.h>
#include <math.h>
#include <string.h>
#include <algorithm>
#include <map>
#include <set>
#include <vector>
#include "lle/LowLevelEngineCore.h"
#include "lle/UString.h"
#include "lle/URandom.h"
#include "lle/GE2DPoint.h"
#include "lle/GEVector.h"
#include "lle/GE3DPoint.h"
#include "lle/GE3DLine.h"
#include "lle/GE3DPlane.h"
#include "lle/GEOrientation.h"
#include "lle/GETransformation.h"
#include "lle/UReferenceCounter.h"
#include "lle/FSFile.h"
#include "lle/U2DPoint.h"
#include "lle/U2DRectangle.h"
#include "lle/U2DPolygon.h"
#include "lle/U2DFractal.h"
#include "lle/GEColor.h"
#include "lle/GETextureCoordinate.h"
#include "lle/GESurface.h"
#include "lle/GETextureManager.h"
#include "lle/GETexture.h"
#include "lle/GETextureSet.h"
#include "lle/GEViewport.h"
#include "lle/GETerrainMesh.h"
#include "ee/EEModOverride.h"   // DEVIATION (AoC as a mod): the mark EE_OVERRIDABLE
#include "platform/PlatThread.h"   // DEVIATION: the change journal's lock

const UString GETerrainMesh::sPlayableWidthID("GETerrainMesh-PlayableWidth");
const UString GETerrainMesh::sPlayableHeightID("GETerrainMesh-PlayableHeight");
const UString GETerrainMesh::sTextureSetID("GETerrainMesh-TextureSet");
const UString GETerrainMesh::sWaterInfoID("GETerrainMesh-WaterInfo");
const UString GETerrainMesh::sZID("GETerrainMesh-Z-ID");
const UString GETerrainMesh::sFractalSeedID("GETerrainMesh-FractalSeed");
const UString GETerrainMesh::sColorLookupID("GETerrainMesh-ColorLookup");

// The eight neighbours of a tile and the shoreline bits a non-water (non-space) neighbour sets (0x10097b98)
// (provisional names).
struct GETMNeighbour {
    long mDX;
    long mDY;
    unsigned long mShoreline;
};

static const GETMNeighbour sNeighbours[8] = {
    { -1, 1, 4 }, { 1, 1, 8 }, { -1, -1, 2 }, { 1, -1, 16 }, { 0, 1, 12 }, { 1, 0, 24 }, { 0, -1, 18 }, { -1, 0, 6 }
};

// FUNCTION: LLE 0x100272f5
// Frees the point row's points and resets it to empty
void GETerrainMesh::GETMPointRow::DeallocateInternalData()
{
    delete[] this->mPoints;
    this->mPoints = NULL;
    this->mStart = 0;
    this->mCount = 0;
}

// FUNCTION: LLE 0x1002730d
// Allocates the point row's points for map columns inStart..inEnd, each sharing the given normal
void GETerrainMesh::GETMPointRow::Initialize(unsigned long inStart, unsigned long inEnd, GEVector* inNormal)
{
    this->mStart = inStart;
    this->mCount = inEnd - inStart + 1;
    this->mPoints = new GETMPoint[this->mCount];
    for (unsigned long i = 0; i < this->mCount; i++)
        this->mPoints[i].mNormal = inNormal;
}

void GETerrainMesh::GETMTileRow::DeallocateInternalData()
{
    delete[] this->mTiles;
    this->mTiles = NULL;
    this->mStart = 0;
    this->mCount = 0;
}

// FUNCTION: LLE 0x1002737a
// Allocates the tile row's tiles for map columns inStart..inEnd
void GETerrainMesh::GETMTileRow::Initialize(unsigned long inStart, unsigned long inEnd)
{
    this->mStart = inStart;
    this->mCount = inEnd - inStart + 1;
    this->mTiles = new GETMTile[this->mCount];
}

// FUNCTION: LLE 0x100273c9
// Creates an empty terrain mesh with the default water animation (period 80) and a 64x64 fractal seeded from the clock
// DEVIATION (AoC as a mod): Art of Conquest's text, in both games (Empire Earth's Low-Level Engine.dll 0x100389b7)
GETerrainMesh::GETerrainMesh()
{
    this->mVisibleWaterTilePercentage = 0.0f;
    this->mPointRows = NULL;
    this->mVisibleSpaceTilePercentage = 0.0f;   // DEVIATION (AoC as a mod): AoC's member; UpdateFogOfWar's 0.0f, read by no base code
    this->mTileRows = NULL;
    this->mPointRowCount = 0;
    this->mTileRowCount = 0;
    this->mSpaceTileCount = 0;   // DEVIATION (AoC as a mod): AoC's member, in both games; the base game's data has no space tile
    this->mWaterAnimationFrame = 0;
    this->mGlobalWaterSetID = 0;
    this->mWaterColorSetID = 0;
    this->mWaterAnimationPeriod = 80;
    this->mWaterTextureScale = -0.71428573f;
    this->mMinimumZ = FLT_MAX;
    this->mMaximumZ = -FLT_MAX;
    this->mFractalSeed = TMGetTime();
    this->mFractal = new U2DFractal(64, 0.0f, 10.5f, this->mFractalSeed);
    this->mChangeLock = PlatMutexCreate();   // DEVIATION: the change journal (TakeChanges)
    this->mChangedAll = true;
    this->mChangeSerial = 0;
    this->mSightSerial = 0;   // DEVIATION (speed): not in the original (GetSightSerial, UpdateFogOfWar)
    this->mVisibleSerial = 0;
    this->mFogKept = false;
    this->mFogAllVisible = false;
    this->mFogSightSerial = this->mFogVisibleSerial = this->mFogChangeSerial = 0;
    this->mPolygonsWanted = true;   // DEVIATION: not in the original (GetPolygonsWanted)
}

// port: the change journal (TakeChanges): a point of the ground changed, or all of it (at most this many points are
// kept, then all of it is taken to have changed)
static const size_t kMaximumChangedPoints = 65536;

void GETerrainMesh::NoteChanged(unsigned long inX, unsigned long inY)
{
    PlatMutexLock(this->mChangeLock);
    this->mChangeSerial++;
    if (!this->mChangedAll) {
        if (this->mChangedPoints.size() < kMaximumChangedPoints)
            this->mChangedPoints.push_back((inY << 16) | (inX & 0xffff));
        else {
            this->mChangedAll = true;
            this->mChangedPoints.clear();
        }
    }
    PlatMutexUnlock(this->mChangeLock);
}

void GETerrainMesh::NoteChangedAll()
{
    PlatMutexLock(this->mChangeLock);
    this->mChangeSerial++;
    this->mChangedAll = true;
    this->mChangedPoints.clear();
    PlatMutexUnlock(this->mChangeLock);
}

bool GETerrainMesh::TakeChanges(std::vector<unsigned long>& outPoints)
{
    PlatMutexLock(this->mChangeLock);
    bool theAll = this->mChangedAll;
    outPoints.swap(this->mChangedPoints);
    this->mChangedPoints.clear();
    this->mChangedAll = false;
    PlatMutexUnlock(this->mChangeLock);
    return theAll;
}

// FUNCTION: LLE 0x1002766d
// Destroys the mesh: deletes its texture sets, skirt and cliff vertices, rows and fractal, and releases the textures
// its terrain and non-animated water materials referenced
// DEVIATION (AoC as a mod): Art of Conquest's text, in both games (Empire Earth's Low-Level Engine.dll 0x10038bf0)
GETerrainMesh::~GETerrainMesh()
{
    PlatMutexDestroy(this->mChangeLock);   // DEVIATION: the change journal (TakeChanges)
    std::map<GETexture*, unsigned long>::iterator theIterator;
    unsigned long i = 0;
    for (; i < this->mRegisteredTextureSets.size(); i++)
        delete this->mRegisteredTextureSets[i];
    for (i = 0; i < this->mEdgeRenderVertices.size(); i++)
        delete this->mEdgeRenderVertices[i];
    // DEVIATION (AoC as a mod): AoC's member, unused by the base game (empty there)
    for (i = 0; i < this->mCliffRenderVertices.size(); i++)
        delete this->mCliffRenderVertices[i];
    delete[] this->mPointRows;
    delete[] this->mTileRows;
    delete this->mFractal;
    for (theIterator = this->mTerrainMaterialMap.begin(); theIterator != this->mTerrainMaterialMap.end(); theIterator++) {
        if (theIterator->first != NULL)
            theIterator->first->Dereference();
    }
    // DEVIATION (AoC as a mod): AoC's member, unused by the base game (empty there)
    i = 0;
    for (theIterator = this->mWaterMaterialMap.begin(); theIterator != this->mWaterMaterialMap.end();
         theIterator++, i++) {
        if (i >= this->mWaterAnimationMaterialList.size() && theIterator->first != NULL)
            theIterator->first->Dereference();
    }
}

// FUNCTION: LLE 0x1002795f
// Recomputes a tile's shoreline bits from its eight neighbours: on a space map from a space tile's non-space
// neighbours (non-space tiles get 0), else from a water tile's land neighbours (land tiles are left alone)
// DEVIATION (AoC as a mod): Art of Conquest's text, in both games (Empire Earth's Low-Level Engine.dll 0x10038e18)
void GETerrainMesh::ComputeShorelines(unsigned long inX, unsigned long inY)
{
    this->NoteChanged(inX, inY);   // DEVIATION: the change journal (TakeChanges)
    long i;
    unsigned long theShoreline;
    unsigned long theX;
    unsigned long theY;
    // DEVIATION (AoC as a mod): a space map's shorelines are its space tiles' (the space bit, GetIsSpaceMap)
    if (this->GetIsSpaceMap()) {
        if (!this->GetIsSpaceTile(inX, inY)) {
            this->SetWaterInfo(inX, inY, 0);
            return;
        }
        theShoreline = 0;
        for (i = 0; i < 8; i++) {
            theX = sNeighbours[i].mDX + inX;
            theY = sNeighbours[i].mDY + inY;
            if (this->GetIsValidTile(theX, theY) && !this->GetIsSpaceTile(theX, theY))
                theShoreline |= sNeighbours[i].mShoreline;
        }
    } else {
        if (!this->GetIsWaterTile(inX, inY))
            return;
        theShoreline = 1;
        for (i = 0; i < 8; i++) {
            theX = sNeighbours[i].mDX + inX;
            theY = sNeighbours[i].mDY + inY;
            if (this->GetIsValidTile(theX, theY) && !this->GetIsWaterTile(theX, theY))
                theShoreline |= sNeighbours[i].mShoreline;
        }
    }
    this->SetWaterInfo(inX, inY, (unsigned char)theShoreline);
}

// FUNCTION: LLE 0x10027aa4
// Computes a map point's normal from its neighbours' heights (missing ones use its own) and stores the quantized normal
// port: theZ, theD are doubles: the original keeps them on the x87 stack, unrounded
void GETerrainMesh::ComputeVertexNormal(unsigned long inX, unsigned long inY)
{
    this->NoteChanged(inX, inY);   // DEVIATION: the change journal (TakeChanges)
    GEVector theNormal;
    GETMPointRow& theRow = this->mPointRows[inY];
    GETMPointRow& theNextRow = this->mPointRows[inY + 1];
    unsigned long theOther;
    double theZ = theRow.mPoints[inX - theRow.mStart].mZ;
    float theNW;
    float theN;
    float theNE;
    float theW;
    double theD;
    if (inY + 1 < this->mPointRowCount) {
        theOther = inX - theNextRow.mStart;
        if (theOther - 1 < theNextRow.mCount)
            theNW = theNextRow.mPoints[theOther - 1].mZ;
        else
            theNW = theZ;
        if (theOther < theNextRow.mCount)
            theN = theNextRow.mPoints[theOther].mZ;
        else
            theN = theZ;
        if (theOther + 1 < theNextRow.mCount)
            theNE = theNextRow.mPoints[theOther + 1].mZ;
        else
            theNE = theZ;
    } else {
        theNW = theZ;
        theN = theZ;
        theNE = theZ;
    }
    // the north heights become the differences in place (NE: SW - NE, N: S - N, NW: NW - SE)
    if (inY - 1 < this->mPointRowCount) {
        GETMPointRow& thePreviousRow = this->mPointRows[inY - 1];
        theOther = inX - thePreviousRow.mStart;
        if (theOther - 1 < thePreviousRow.mCount)
            theNE = thePreviousRow.mPoints[theOther - 1].mZ - theNE;
        else
            theNE = theZ - theNE;
        if (theOther < thePreviousRow.mCount)
            theN = thePreviousRow.mPoints[theOther].mZ - theN;
        else
            theN = theZ - theN;
        if (theOther + 1 < thePreviousRow.mCount)
            theNW = theNW - thePreviousRow.mPoints[theOther + 1].mZ;
        else
            theNW = theNW - theZ;
    } else {
        theNW = theNW - theZ;
        theN = theZ - theN;
        theNE = theZ - theNE;
    }
    if ((inX - theRow.mStart) - 1 < theRow.mCount)
        theW = theRow.mPoints[inX - theRow.mStart - 1].mZ;
    else
        theW = theZ;
    if ((inX - theRow.mStart) + 1 < theRow.mCount)
        theD = theW - theRow.mPoints[inX - theRow.mStart + 1].mZ;
    else
        theD = theW - theZ;
    theNW = theNW * 0.70710677f;
    theNE = theNE * 0.70710677f;
    theNormal.SetX(theD + theNE + theNW);
    theNormal.SetY(theNE + theN - theNW);
    theNormal.SetZ(5.0f);
    theRow.mPoints[inX - theRow.mStart].mNormal = theNormal.GetQuantizedVersion();
}

// FUNCTION: LLE 0x10027c53
// Rebuilds the mesh as a flat diamond map of inWidth x inHeight tiles: tile and point rows, edge sums, map-edge planes,
// every height 0 and every normal straight up
// DEVIATION (AoC as a mod): Art of Conquest's text, in both games (Empire Earth's Low-Level Engine.dll 0x1003918d)
void GETerrainMesh::CreateFlatMesh(long inWidth, long inHeight)
{
    this->NoteChangedAll();   // DEVIATION: the change journal (TakeChanges)
    GEVector theUp(0.0f, 0.0f, 1.0f);
    GEVector* theNormal = theUp.GetQuantizedVersion();
    unsigned long theBottomCount = 0;
    unsigned long theTopCount = 0;
    unsigned long theStart = inHeight - 1;
    unsigned long theEnd = inHeight;
    bool theStartFalling = true;
    bool theEndRising = true;
    unsigned long i;
    unsigned long j;
    delete[] this->mPointRows;
    delete[] this->mTileRows;
    // DEVIATION (AoC as a mod): AoC's member, unused by the base game
    this->mSpaceTileCount = 0;
    this->mPlayableWidth = inWidth;
    this->mPlayableHeight = inHeight;
    this->mTileRowCount = inWidth + inHeight;
    this->mLeftEdge = inHeight - 1;
    this->mTopEdge = inHeight;
    this->mRightEdge = inWidth + inHeight - 1 + inWidth;
    this->mBottomEdge = inHeight;
    this->mTileRows = new GETMTileRow[this->mTileRowCount];
    for (i = 0; i < this->mTileRowCount; i++) {
        this->mTileRows[i].Initialize(theStart, theEnd);
        if (theStartFalling) {
            if (theStart != 0)
                theStart--;
            else
                theStartFalling = false;
        } else
            theStart++;
        if (theEndRising) {
            if (theEnd != this->mTileRowCount - 1)
                theEnd++;
            else
                theEndRising = false;
        } else
            theEnd--;
    }
    theStart = inHeight - 1;
    theEnd = inHeight + 1;
    theStartFalling = true;
    theEndRising = true;
    this->mPointRowCount = inWidth + inHeight + 1;
    this->mPointRows = new GETMPointRow[this->mPointRowCount];
    for (j = 0; j < this->mPointRowCount; j++) {
        this->mPointRows[j].Initialize(theStart, theEnd, theNormal);
        if (theStartFalling) {
            if (theStart != 0)
                theStart--;
            else {
                theBottomCount++;
                if (theBottomCount == 2)
                    theStartFalling = false;
            }
        } else
            theStart++;
        if (theEndRising) {
            if (theEnd != this->mPointRowCount - 1)
                theEnd++;
            else {
                theTopCount++;
                if (theTopCount == 2)
                    theEndRising = false;
            }
        } else
            theEnd--;
    }
    this->InitializePlanes();
    this->mMinimumZ = 0.0f;
    this->mMaximumZ = 0.0f;
}

// FUNCTION: LLE 0x10027e8e
// Adds a skirt vertex at (inX, inY, inZ) with a black, fully visible render vertex
void GETerrainMesh::CreateNewEdgeVertex(long inX, long inY, float inZ)
{
    GETMRenderVertex* theVertex;
    this->mEdgeWorldPoints.push_back(GE3DPoint((float)inX, (float)inY, inZ));
    theVertex = new GETMRenderVertex;
    theVertex->mColor.SetRed(0.0f);
    theVertex->mColor.SetGreen(0.0f);
    theVertex->mColor.SetBlue(0.0f);
    theVertex->mVisibility = 1.0f;
    theVertex->mClipFlags = 0x3f;
    this->mEdgeRenderVertices.push_back(theVertex);
}

// FUNCTION: LLE 0x10027f0a
// Fills the next polygon with three skirt vertices (indices relative to inBase), adds it to the untextured material
// and advances to the next polygon
void GETerrainMesh::DefineNewEdgePolygon(unsigned long inBase, unsigned long inVertex0, unsigned long inVertex1, unsigned long inVertex2,
                                         GETMPolygon*& ioPolygon)
{
    // port: a skirt polygon the polygon array has no room for is left out
    if (ioPolygon == this->mTerrainPolygons + GETM_TERRAIN_POLYGONS)
        return;
    ioPolygon->mVertices[0] = this->mEdgeRenderVertices[inVertex0 + inBase];
    ioPolygon->mVertices[1] = this->mEdgeRenderVertices[inVertex1 + inBase];
    ioPolygon->mVertices[2] = this->mEdgeRenderVertices[inVertex2 + inBase];
    ioPolygon->mAlpha[0] = 1.0f;
    ioPolygon->mAlpha[1] = 1.0f;
    ioPolygon->mAlpha[2] = 1.0f;
    this->mTerrainMaterialList[0].mPolygons.push_back(ioPolygon);
    ioPolygon++;
    this->mVisiblePolyCount++;
}

// Not inlined: the out-of-line copy follows its first user (0x100282f5) (provisional name).
// FUNCTION: LLE 0x100282f5
// Returns false only when both camera-space end points lie outside the same frustum plane (near, far or a side)
inline bool IsSegmentInFrustum(const GEViewport& inViewport, const GE3DPoint& inStart, const GE3DPoint& inEnd)
{
    if (inViewport.GetFrontClippingDistance() > inStart.GetY() &&
        inViewport.GetFrontClippingDistance() > inEnd.GetY())
        return false;
    else if (inViewport.GetRearClippingDistance() < inStart.GetY() &&
        inViewport.GetRearClippingDistance() < inEnd.GetY())
        return false;
    else if (!inViewport.GetLeftPlane().IsPointOnOrAbovePlane(inStart) &&
        !inViewport.GetLeftPlane().IsPointOnOrAbovePlane(inEnd))
        return false;
    else if (!inViewport.GetRightPlane().IsPointOnOrAbovePlane(inStart) &&
        !inViewport.GetRightPlane().IsPointOnOrAbovePlane(inEnd))
        return false;
    else if (!inViewport.GetTopPlane().IsPointOnOrAbovePlane(inStart) &&
        !inViewport.GetTopPlane().IsPointOnOrAbovePlane(inEnd))
        return false;
    else if (!inViewport.GetBottomPlane().IsPointOnOrAbovePlane(inStart) &&
        !inViewport.GetBottomPlane().IsPointOnOrAbovePlane(inEnd))
        return false;
    else
        return true;
}

// One per map edge. Not inlined: each out-of-line copy follows its Generate*EdgePolygons user (provisional names).
// FUNCTION: LLE 0x1002821c
// Returns whether the back skirt from map point (inX, inY), inDepth tiles (+x, -y), is in view; false off the map
inline bool IsBackEdgeVisible(const GEViewport& inViewport, const GETerrainMesh& inMesh, long inX, long inY,
                              long inDepth)
{
    GE3DPoint theCameraStart;
    GE3DPoint theCameraEnd;
    GE3DPoint theStart;
    GE3DPoint theEnd;
    if (!inMesh.GetIsValidPoint(inX, inY))
        return false;
    theStart.SetX((float)inX);
    theStart.SetY((float)inY);
    theStart.SetZ(0.0f);
    theEnd.SetX((float)(inX + inDepth));
    theEnd.SetY((float)(inY - inDepth));
    theEnd.SetZ(0.0f);
    inViewport.GetCameraInverse().Apply(theStart, theCameraStart);
    inViewport.GetCameraInverse().Apply(theEnd, theCameraEnd);
    return IsSegmentInFrustum(inViewport, theCameraStart, theCameraEnd);
}

// FUNCTION: LLE 0x100298ae
// Returns whether the front skirt from map point (inX, inY), inDepth tiles (-x, +y), is in view; false off the map
inline bool IsFrontEdgeVisible(const GEViewport& inViewport, const GETerrainMesh& inMesh, long inX, long inY,
                               long inDepth)
{
    GE3DPoint theCameraStart;
    GE3DPoint theCameraEnd;
    GE3DPoint theStart;
    GE3DPoint theEnd;
    if (!inMesh.GetIsValidPoint(inX, inY))
        return false;
    theStart.SetX((float)inX);
    theStart.SetY((float)inY);
    theStart.SetZ(0.0f);
    theEnd.SetX((float)(inX - inDepth));
    theEnd.SetY((float)(inY + inDepth));
    theEnd.SetZ(0.0f);
    inViewport.GetCameraInverse().Apply(theStart, theCameraStart);
    inViewport.GetCameraInverse().Apply(theEnd, theCameraEnd);
    return IsSegmentInFrustum(inViewport, theCameraStart, theCameraEnd);
}

// FUNCTION: LLE 0x10029c11
// Returns whether the left skirt from map point (inX, inY), inDepth tiles (-x, -y), is in view; false off the map
inline bool IsLeftEdgeVisible(const GEViewport& inViewport, const GETerrainMesh& inMesh, long inX, long inY,
                              long inDepth)
{
    GE3DPoint theCameraStart;
    GE3DPoint theCameraEnd;
    GE3DPoint theStart;
    GE3DPoint theEnd;
    if (!inMesh.GetIsValidPoint(inX, inY))
        return false;
    theStart.SetX((float)inX);
    theStart.SetY((float)inY);
    theStart.SetZ(0.0f);
    theEnd.SetX((float)(inX - inDepth));
    theEnd.SetY((float)(inY - inDepth));
    theEnd.SetZ(0.0f);
    inViewport.GetCameraInverse().Apply(theStart, theCameraStart);
    inViewport.GetCameraInverse().Apply(theEnd, theCameraEnd);
    return IsSegmentInFrustum(inViewport, theCameraStart, theCameraEnd);
}

// FUNCTION: LLE 0x10029f84
// Returns whether the right skirt from map point (inX, inY), inDepth tiles (+x, +y), is in view; false off the map
inline bool IsRightEdgeVisible(const GEViewport& inViewport, const GETerrainMesh& inMesh, long inX, long inY,
                               long inDepth)
{
    GE3DPoint theCameraStart;
    GE3DPoint theCameraEnd;
    GE3DPoint theStart;
    GE3DPoint theEnd;
    if (!inMesh.GetIsValidPoint(inX, inY))
        return false;
    theStart.SetX((float)inX);
    theStart.SetY((float)inY);
    theStart.SetZ(0.0f);
    theEnd.SetX((float)(inX + inDepth));
    theEnd.SetY((float)(inY + inDepth));
    theEnd.SetZ(0.0f);
    inViewport.GetCameraInverse().Apply(theStart, theCameraStart);
    inViewport.GetCameraInverse().Apply(theEnd, theCameraEnd);
    return IsSegmentInFrustum(inViewport, theCameraStart, theCameraEnd);
}

// FUNCTION: LLE 0x10027f81
// Extends the visible back edge strip while its skirt stays in view, then builds the back skirt out to the camera's
// rear clip depth (three vertices per edge point, four triangles per step)
void GETerrainMesh::GenerateBackEdgePolygons(const GEViewport& inViewport, U2DPoint<long> (&ioEdge)[2],
                                             GETMPolygon*& ioPolygon, unsigned long& ioVertexBase)
{
    GE3DPoint theStart;
    GEVector theNormal;
    GE3DLine theLine;
    float theDistance;
    float theLimit;
    long theDepth;
    long theX;
    long theY;
    const GETransformation& theCamera = inViewport.GetCamera();
    theStart.SetX(theCamera.GetX());
    theStart.SetY(theCamera.GetY());
    theStart.SetZ(theCamera.GetZ());
    this->mBackPlane.GetNormal().Scale(-1.0f, theNormal);
    theLine.SetStart(theStart);
    theLine.SetDirection(theNormal);
    if (theLine.Intersects(this->mBackPlane, theDistance) && theDistance > 0.0f)
        theLimit = inViewport.GetRearClippingDistance() - theDistance + 1.0f;
    else
        theLimit = inViewport.GetRearClippingDistance();
    theDepth = UMFloor(theLimit);
    while (IsBackEdgeVisible(inViewport, *this, ioEdge[0].GetX() - 1, ioEdge[0].GetY() - 1, theDepth)) {
        ioEdge[0].SetX(ioEdge[0].GetX() - 1);
        ioEdge[0].SetY(ioEdge[0].GetY() - 1);
    }
    if (this->GetIsValidTile(ioEdge[0].GetX() - 1, ioEdge[0].GetY() - 1)) {
        ioEdge[0].SetX(ioEdge[0].GetX() - 1);
        ioEdge[0].SetY(ioEdge[0].GetY() - 1);
    }
    while (IsBackEdgeVisible(inViewport, *this, ioEdge[1].GetX() + 1, ioEdge[1].GetY() + 1, theDepth)) {
        ioEdge[1].SetX(ioEdge[1].GetX() + 1);
        ioEdge[1].SetY(ioEdge[1].GetY() + 1);
    }
    if (this->GetIsValidTile(ioEdge[1].GetX() + 1, ioEdge[1].GetY() + 1)) {
        ioEdge[1].SetX(ioEdge[1].GetX() + 1);
        ioEdge[1].SetY(ioEdge[1].GetY() + 1);
    }
    for (theX = ioEdge[0].GetX(), theY = ioEdge[0].GetY(); theX <= ioEdge[1].GetX(); theX++, theY++) {
        this->CreateNewEdgeVertex(theX, theY, this->GetZ(theX, theY));
        this->CreateNewEdgeVertex(theX + 5, theY - 5, 0.0f);
        this->CreateNewEdgeVertex(theX + theDepth, theY - theDepth, 0.0f);
        if (theX == ioEdge[0].GetX())
            continue;
        this->DefineNewEdgePolygon(ioVertexBase, 0, 4, 1, ioPolygon);
        this->DefineNewEdgePolygon(ioVertexBase, 0, 3, 4, ioPolygon);
        this->DefineNewEdgePolygon(ioVertexBase, 1, 5, 2, ioPolygon);
        this->DefineNewEdgePolygon(ioVertexBase, 1, 4, 5, ioPolygon);
        ioVertexBase += 3;
    }
    ioVertexBase += 3;
}

// FUNCTION: LLE 0x100283d9
// Builds the back-left corner skirt: a lone back or left strip ending at the corner is extended 1000 tiles past it;
// with both strips visible, a seven-vertex fan joins them
void GETerrainMesh::GenerateCornerBackLeftPolygons(const GEViewport& inViewport, U2DPoint<long> (&inEdgeA)[2],
                                                   bool inHasEdgeA, U2DPoint<long> (&inEdgeB)[2], bool inHasEdgeB,
                                                   GETMPolygon*& ioPolygon, unsigned long& ioVertexBase)
{
    GEVector theNormal;
    GE3DPoint theStart;
    GE3DLine theLine;
    float theDistance;
    float theLimit;
    long theDepthA;
    long theDepthB;
    long theX;
    long theY;
    float theZ;
    const GETransformation& theCamera = inViewport.GetCamera();
    theStart.SetX(theCamera.GetX());
    theStart.SetY(theCamera.GetY());
    theStart.SetZ(theCamera.GetZ());
    this->mBackPlane.GetNormal().Scale(-1.0f, theNormal);
    theLine.Define(theStart, theNormal);
    if (theLine.Intersects(this->mBackPlane, theDistance) && theDistance > 0.0f)
        theLimit = inViewport.GetRearClippingDistance() - theDistance + 1.0f;
    else
        theLimit = inViewport.GetRearClippingDistance();
    theDepthA = UMFloor(theLimit);
    this->mLeftPlane.GetNormal().Scale(-1.0f, theNormal);
    theLine.Define(theStart, theNormal);
    if (theLine.Intersects(this->mLeftPlane, theDistance) && theDistance > 0.0f)
        theLimit = inViewport.GetRearClippingDistance() - theDistance + 1.0f;
    else
        theLimit = inViewport.GetRearClippingDistance();
    theDepthB = UMFloor(theLimit);
    if (inHasEdgeA && !inHasEdgeB) {
        if (this->GetIsValidTile(inEdgeA[0].GetX() - 1, inEdgeA[0].GetY() - 1))
            return;
        theX = inEdgeA[0].GetX();
        theY = inEdgeA[0].GetY();
        theZ = this->GetZ(theX, theY);
        this->CreateNewEdgeVertex(theX, theY, theZ);
        this->CreateNewEdgeVertex(theX + 5, theY - 5, 0.0f);
        this->CreateNewEdgeVertex(theX + theDepthA, theY - theDepthA, 0.0f);
        theX -= 1000;
        theY -= 1000;
        this->CreateNewEdgeVertex(theX, theY, theZ);
        this->CreateNewEdgeVertex(theX + 5, theY - 5, 0.0f);
        this->CreateNewEdgeVertex(theX + theDepthA, theY - theDepthA, 0.0f);
        this->DefineNewEdgePolygon(ioVertexBase, 0, 4, 1, ioPolygon);
        this->DefineNewEdgePolygon(ioVertexBase, 0, 3, 4, ioPolygon);
        this->DefineNewEdgePolygon(ioVertexBase, 1, 4, 5, ioPolygon);
        this->DefineNewEdgePolygon(ioVertexBase, 1, 5, 2, ioPolygon);
        ioVertexBase += 6;
    } else if (!inHasEdgeA && inHasEdgeB) {
        if (this->GetIsValidTile(inEdgeB[1].GetX() + 1, inEdgeB[1].GetY() - 1))
            return;
        theX = inEdgeB[1].GetX();
        theY = inEdgeB[1].GetY();
        theZ = this->GetZ(theX, theY);
        this->CreateNewEdgeVertex(theX, theY, theZ);
        this->CreateNewEdgeVertex(theX - 5, theY - 5, 0.0f);
        this->CreateNewEdgeVertex(theX - theDepthB, theY - theDepthB, 0.0f);
        theX += 1000;
        theY -= 1000;
        this->CreateNewEdgeVertex(theX, theY, theZ);
        this->CreateNewEdgeVertex(theX - 5, theY - 5, 0.0f);
        this->CreateNewEdgeVertex(theX - theDepthB, theY - theDepthB, 0.0f);
        this->DefineNewEdgePolygon(ioVertexBase, 0, 4, 1, ioPolygon);
        this->DefineNewEdgePolygon(ioVertexBase, 0, 3, 4, ioPolygon);
        this->DefineNewEdgePolygon(ioVertexBase, 1, 4, 5, ioPolygon);
        this->DefineNewEdgePolygon(ioVertexBase, 1, 5, 2, ioPolygon);
        ioVertexBase += 6;
    } else if (inHasEdgeA && inHasEdgeB) {
        theX = inEdgeA[0].GetX();
        theY = inEdgeA[0].GetY();
        this->CreateNewEdgeVertex(theX, theY, this->GetZ(theX, theY));
        this->CreateNewEdgeVertex(theX - 5, theY - 5, 0.0f);
        this->CreateNewEdgeVertex(theX, theY - 7, 0.0f);
        this->CreateNewEdgeVertex(theX + 5, theY - 5, 0.0f);
        this->CreateNewEdgeVertex(theX - theDepthB, theY - theDepthB, 0.0f);
        theX += theDepthA;
        theY -= theDepthA;
        this->CreateNewEdgeVertex(theX - theDepthB, theY - theDepthB, 0.0f);
        this->CreateNewEdgeVertex(theX, theY, 0.0f);
        this->DefineNewEdgePolygon(ioVertexBase, 0, 2, 1, ioPolygon);
        this->DefineNewEdgePolygon(ioVertexBase, 0, 3, 2, ioPolygon);
        this->DefineNewEdgePolygon(ioVertexBase, 1, 2, 4, ioPolygon);
        this->DefineNewEdgePolygon(ioVertexBase, 2, 3, 6, ioPolygon);
        this->DefineNewEdgePolygon(ioVertexBase, 2, 6, 4, ioPolygon);
        this->DefineNewEdgePolygon(ioVertexBase, 4, 6, 5, ioPolygon);
        ioVertexBase += 7;
    }
}

// FUNCTION: LLE 0x10028860
// Builds the back-right corner skirt: a lone back or right strip ending at the corner is extended 1000 tiles past it;
// with both strips visible, a seven-vertex fan joins them
void GETerrainMesh::GenerateCornerBackRightPolygons(const GEViewport& inViewport, U2DPoint<long> (&inEdgeA)[2],
                                                    bool inHasEdgeA, U2DPoint<long> (&inEdgeB)[2], bool inHasEdgeB,
                                                    GETMPolygon*& ioPolygon, unsigned long& ioVertexBase)
{
    GEVector theNormal;
    GE3DPoint theStart;
    GE3DLine theLine;
    float theDistance;
    float theLimit;
    long theDepthA;
    long theDepthB;
    long theX;
    long theY;
    float theZ;
    const GETransformation& theCamera = inViewport.GetCamera();
    theStart.SetX(theCamera.GetX());
    theStart.SetY(theCamera.GetY());
    theStart.SetZ(theCamera.GetZ());
    this->mBackPlane.GetNormal().Scale(-1.0f, theNormal);
    theLine.Define(theStart, theNormal);
    if (theLine.Intersects(this->mBackPlane, theDistance) && theDistance > 0.0f)
        theLimit = inViewport.GetRearClippingDistance() - theDistance + 1.0f;
    else
        theLimit = inViewport.GetRearClippingDistance();
    theDepthA = UMFloor(theLimit);
    this->mRightPlane.GetNormal().Scale(-1.0f, theNormal);
    theLine.Define(theStart, theNormal);
    if (theLine.Intersects(this->mRightPlane, theDistance) && theDistance > 0.0f)
        theLimit = inViewport.GetRearClippingDistance() - theDistance + 1.0f;
    else
        theLimit = inViewport.GetRearClippingDistance();
    theDepthB = UMFloor(theLimit);
    if (inHasEdgeA && !inHasEdgeB) {
        if (this->GetIsValidTile(inEdgeA[1].GetX() + 1, inEdgeA[1].GetY() + 1))
            return;
        theX = inEdgeA[1].GetX();
        theY = inEdgeA[1].GetY();
        theZ = this->GetZ(theX, theY);
        this->CreateNewEdgeVertex(theX, theY, theZ);
        this->CreateNewEdgeVertex(theX + 5, theY - 5, 0.0f);
        this->CreateNewEdgeVertex(theX + theDepthA, theY - theDepthA, 0.0f);
        theX += 1000;
        theY += 1000;
        this->CreateNewEdgeVertex(theX, theY, theZ);
        this->CreateNewEdgeVertex(theX + 5, theY - 5, 0.0f);
        this->CreateNewEdgeVertex(theX + theDepthA, theY - theDepthA, 0.0f);
        this->DefineNewEdgePolygon(ioVertexBase, 0, 4, 1, ioPolygon);
        this->DefineNewEdgePolygon(ioVertexBase, 0, 3, 4, ioPolygon);
        this->DefineNewEdgePolygon(ioVertexBase, 1, 4, 5, ioPolygon);
        this->DefineNewEdgePolygon(ioVertexBase, 1, 5, 2, ioPolygon);
        ioVertexBase += 6;
    } else if (!inHasEdgeA && inHasEdgeB) {
        if (this->GetIsValidTile(inEdgeB[1].GetX() + 1, inEdgeB[1].GetY() - 1))
            return;
        theX = inEdgeB[1].GetX();
        theY = inEdgeB[1].GetY();
        theZ = this->GetZ(theX, theY);
        this->CreateNewEdgeVertex(theX, theY, theZ);
        this->CreateNewEdgeVertex(theX + 5, theY + 5, 0.0f);
        this->CreateNewEdgeVertex(theX + theDepthB, theY + theDepthB, 0.0f);
        theX += 1000;
        theY -= 1000;
        this->CreateNewEdgeVertex(theX, theY, theZ);
        this->CreateNewEdgeVertex(theX + 5, theY + 5, 0.0f);
        this->CreateNewEdgeVertex(theX + theDepthB, theY + theDepthB, 0.0f);
        this->DefineNewEdgePolygon(ioVertexBase, 0, 4, 1, ioPolygon);
        this->DefineNewEdgePolygon(ioVertexBase, 0, 3, 4, ioPolygon);
        this->DefineNewEdgePolygon(ioVertexBase, 1, 4, 5, ioPolygon);
        this->DefineNewEdgePolygon(ioVertexBase, 1, 5, 2, ioPolygon);
        ioVertexBase += 6;
    } else if (inHasEdgeA && inHasEdgeB) {
        theX = inEdgeA[1].GetX();
        theY = inEdgeA[1].GetY();
        this->CreateNewEdgeVertex(theX, theY, this->GetZ(theX, theY));
        this->CreateNewEdgeVertex(theX + 5, theY + 5, 0.0f);
        this->CreateNewEdgeVertex(theX + 7, theY, 0.0f);
        this->CreateNewEdgeVertex(theX + 5, theY - 5, 0.0f);
        this->CreateNewEdgeVertex(theX + theDepthB, theY + theDepthB, 0.0f);
        theX += theDepthA;
        theY -= theDepthA;
        this->CreateNewEdgeVertex(theX + theDepthB, theY + theDepthB, 0.0f);
        this->CreateNewEdgeVertex(theX, theY, 0.0f);
        this->DefineNewEdgePolygon(ioVertexBase, 0, 2, 1, ioPolygon);
        this->DefineNewEdgePolygon(ioVertexBase, 0, 3, 2, ioPolygon);
        this->DefineNewEdgePolygon(ioVertexBase, 1, 2, 4, ioPolygon);
        this->DefineNewEdgePolygon(ioVertexBase, 2, 3, 6, ioPolygon);
        this->DefineNewEdgePolygon(ioVertexBase, 2, 6, 4, ioPolygon);
        this->DefineNewEdgePolygon(ioVertexBase, 4, 6, 5, ioPolygon);
        ioVertexBase += 7;
    }
}

// FUNCTION: LLE 0x10028d03
// Builds the front-left corner skirt: a lone front or left strip ending at the corner is extended 1000 tiles past it;
// with both strips visible, a seven-vertex fan joins them
void GETerrainMesh::GenerateCornerFrontLeftPolygons(const GEViewport& inViewport, U2DPoint<long> (&inEdgeA)[2],
                                                    bool inHasEdgeA, U2DPoint<long> (&inEdgeB)[2], bool inHasEdgeB,
                                                    GETMPolygon*& ioPolygon, unsigned long& ioVertexBase)
{
    GEVector theNormal;
    GE3DPoint theStart;
    GE3DLine theLine;
    float theDistance;
    float theLimit;
    long theDepthA;
    long theDepthB;
    long theX;
    long theY;
    float theZ;
    const GETransformation& theCamera = inViewport.GetCamera();
    theStart.SetX(theCamera.GetX());
    theStart.SetY(theCamera.GetY());
    theStart.SetZ(theCamera.GetZ());
    this->mFrontPlane.GetNormal().Scale(-1.0f, theNormal);
    theLine.Define(theStart, theNormal);
    if (theLine.Intersects(this->mFrontPlane, theDistance) && theDistance > 0.0f)
        theLimit = inViewport.GetRearClippingDistance() - theDistance + 1.0f;
    else
        theLimit = inViewport.GetRearClippingDistance();
    theDepthA = UMFloor(theLimit);
    this->mLeftPlane.GetNormal().Scale(-1.0f, theNormal);
    theLine.Define(theStart, theNormal);
    if (theLine.Intersects(this->mLeftPlane, theDistance) && theDistance > 0.0f)
        theLimit = inViewport.GetRearClippingDistance() - theDistance + 1.0f;
    else
        theLimit = inViewport.GetRearClippingDistance();
    theDepthB = UMFloor(theLimit);
    if (inHasEdgeA && !inHasEdgeB) {
        if (this->GetIsValidTile(inEdgeA[0].GetX() - 1, inEdgeA[0].GetY() - 1))
            return;
        theX = inEdgeA[0].GetX();
        theY = inEdgeA[0].GetY();
        theZ = this->GetZ(theX, theY);
        this->CreateNewEdgeVertex(theX, theY, theZ);
        this->CreateNewEdgeVertex(theX - 5, theY + 5, 0.0f);
        this->CreateNewEdgeVertex(theX - theDepthA, theY + theDepthA, 0.0f);
        theX -= 1000;
        theY -= 1000;
        this->CreateNewEdgeVertex(theX, theY, theZ);
        this->CreateNewEdgeVertex(theX - 5, theY + 5, 0.0f);
        this->CreateNewEdgeVertex(theX - theDepthA, theY + theDepthA, 0.0f);
        this->DefineNewEdgePolygon(ioVertexBase, 0, 4, 1, ioPolygon);
        this->DefineNewEdgePolygon(ioVertexBase, 0, 3, 4, ioPolygon);
        this->DefineNewEdgePolygon(ioVertexBase, 1, 4, 5, ioPolygon);
        this->DefineNewEdgePolygon(ioVertexBase, 1, 5, 2, ioPolygon);
        ioVertexBase += 6;
    } else if (!inHasEdgeA && inHasEdgeB) {
        if (this->GetIsValidTile(inEdgeB[0].GetX() - 1, inEdgeB[0].GetY() + 1))
            return;
        theX = inEdgeB[0].GetX();
        theY = inEdgeB[0].GetY();
        theZ = this->GetZ(theX, theY);
        this->CreateNewEdgeVertex(theX, theY, theZ);
        this->CreateNewEdgeVertex(theX - 5, theY - 5, 0.0f);
        this->CreateNewEdgeVertex(theX - theDepthB, theY - theDepthB, 0.0f);
        theX -= 1000;
        theY += 1000;
        this->CreateNewEdgeVertex(theX, theY, theZ);
        this->CreateNewEdgeVertex(theX - 5, theY - 5, 0.0f);
        this->CreateNewEdgeVertex(theX - theDepthB, theY - theDepthB, 0.0f);
        this->DefineNewEdgePolygon(ioVertexBase, 0, 4, 1, ioPolygon);
        this->DefineNewEdgePolygon(ioVertexBase, 0, 3, 4, ioPolygon);
        this->DefineNewEdgePolygon(ioVertexBase, 1, 4, 5, ioPolygon);
        this->DefineNewEdgePolygon(ioVertexBase, 1, 5, 2, ioPolygon);
        ioVertexBase += 6;
    } else if (inHasEdgeA && inHasEdgeB) {
        theX = inEdgeA[0].GetX();
        theY = inEdgeA[0].GetY();
        this->CreateNewEdgeVertex(theX, theY, this->GetZ(theX, theY));
        this->CreateNewEdgeVertex(theX - 5, theY + 5, 0.0f);
        this->CreateNewEdgeVertex(theX - 7, theY, 0.0f);
        this->CreateNewEdgeVertex(theX - 5, theY - 5, 0.0f);
        this->CreateNewEdgeVertex(theX - theDepthA, theY + theDepthA, 0.0f);
        theX -= theDepthB;
        theY -= theDepthB;
        this->CreateNewEdgeVertex(theX - theDepthA, theY + theDepthA, 0.0f);
        this->CreateNewEdgeVertex(theX, theY, 0.0f);
        this->DefineNewEdgePolygon(ioVertexBase, 0, 2, 1, ioPolygon);
        this->DefineNewEdgePolygon(ioVertexBase, 0, 3, 2, ioPolygon);
        this->DefineNewEdgePolygon(ioVertexBase, 1, 2, 4, ioPolygon);
        this->DefineNewEdgePolygon(ioVertexBase, 2, 3, 6, ioPolygon);
        this->DefineNewEdgePolygon(ioVertexBase, 2, 6, 4, ioPolygon);
        this->DefineNewEdgePolygon(ioVertexBase, 4, 6, 5, ioPolygon);
        ioVertexBase += 7;
    }
}

// FUNCTION: LLE 0x10029189
// Builds the front-right corner skirt: a lone front or right strip ending at the corner is extended 1000 tiles past it;
// with both strips visible, a seven-vertex fan joins them
void GETerrainMesh::GenerateCornerFrontRightPolygons(const GEViewport& inViewport, U2DPoint<long> (&inEdgeA)[2],
                                                     bool inHasEdgeA, U2DPoint<long> (&inEdgeB)[2], bool inHasEdgeB,
                                                     GETMPolygon*& ioPolygon, unsigned long& ioVertexBase)
{
    GEVector theNormal;
    GE3DPoint theStart;
    GE3DLine theLine;
    float theDistance;
    float theLimit;
    long theDepthA;
    long theDepthB;
    long theX;
    long theY;
    float theZ;
    const GETransformation& theCamera = inViewport.GetCamera();
    theStart.SetX(theCamera.GetX());
    theStart.SetY(theCamera.GetY());
    theStart.SetZ(theCamera.GetZ());
    this->mFrontPlane.GetNormal().Scale(-1.0f, theNormal);
    theLine.Define(theStart, theNormal);
    if (theLine.Intersects(this->mFrontPlane, theDistance) && theDistance > 0.0f)
        theLimit = inViewport.GetRearClippingDistance() - theDistance + 1.0f;
    else
        theLimit = inViewport.GetRearClippingDistance();
    theDepthA = UMFloor(theLimit);
    this->mRightPlane.GetNormal().Scale(-1.0f, theNormal);
    theLine.Define(theStart, theNormal);
    if (theLine.Intersects(this->mRightPlane, theDistance) && theDistance > 0.0f)
        theLimit = inViewport.GetRearClippingDistance() - theDistance + 1.0f;
    else
        theLimit = inViewport.GetRearClippingDistance();
    theDepthB = UMFloor(theLimit);
    if (inHasEdgeA && !inHasEdgeB) {
        if (this->GetIsValidTile(inEdgeA[1].GetX() + 1, inEdgeA[1].GetY() + 1))
            return;
        theX = inEdgeA[1].GetX();
        theY = inEdgeA[1].GetY();
        theZ = this->GetZ(theX, theY);
        this->CreateNewEdgeVertex(theX, theY, theZ);
        this->CreateNewEdgeVertex(theX - 5, theY + 5, 0.0f);
        this->CreateNewEdgeVertex(theX - theDepthA, theY + theDepthA, 0.0f);
        theX += 1000;
        theY += 1000;
        this->CreateNewEdgeVertex(theX, theY, theZ);
        this->CreateNewEdgeVertex(theX - 5, theY + 5, 0.0f);
        this->CreateNewEdgeVertex(theX - theDepthA, theY + theDepthA, 0.0f);
        this->DefineNewEdgePolygon(ioVertexBase, 0, 4, 1, ioPolygon);
        this->DefineNewEdgePolygon(ioVertexBase, 0, 3, 4, ioPolygon);
        this->DefineNewEdgePolygon(ioVertexBase, 1, 4, 5, ioPolygon);
        this->DefineNewEdgePolygon(ioVertexBase, 1, 5, 2, ioPolygon);
        ioVertexBase += 6;
    } else if (!inHasEdgeA && inHasEdgeB) {
        if (this->GetIsValidTile(inEdgeB[0].GetX() - 1, inEdgeB[0].GetY() + 1))
            return;
        theX = inEdgeB[0].GetX();
        theY = inEdgeB[0].GetY();
        theZ = this->GetZ(theX, theY);
        this->CreateNewEdgeVertex(theX, theY, theZ);
        this->CreateNewEdgeVertex(theX + 5, theY + 5, 0.0f);
        this->CreateNewEdgeVertex(theX + theDepthB, theY + theDepthB, 0.0f);
        theX -= 1000;
        theY += 1000;
        this->CreateNewEdgeVertex(theX, theY, theZ);
        this->CreateNewEdgeVertex(theX + 5, theY + 5, 0.0f);
        this->CreateNewEdgeVertex(theX + theDepthB, theY + theDepthB, 0.0f);
        this->DefineNewEdgePolygon(ioVertexBase, 0, 4, 1, ioPolygon);
        this->DefineNewEdgePolygon(ioVertexBase, 0, 3, 4, ioPolygon);
        this->DefineNewEdgePolygon(ioVertexBase, 1, 4, 5, ioPolygon);
        this->DefineNewEdgePolygon(ioVertexBase, 1, 5, 2, ioPolygon);
        ioVertexBase += 6;
    } else if (inHasEdgeA && inHasEdgeB) {
        theX = inEdgeA[1].GetX();
        theY = inEdgeA[1].GetY();
        this->CreateNewEdgeVertex(theX, theY, this->GetZ(theX, theY));
        this->CreateNewEdgeVertex(theX - 5, theY + 5, 0.0f);
        this->CreateNewEdgeVertex(theX, theY + 7, 0.0f);
        this->CreateNewEdgeVertex(theX + 5, theY + 5, 0.0f);
        this->CreateNewEdgeVertex(theX - theDepthA, theY + theDepthA, 0.0f);
        theX += theDepthB;
        theY += theDepthB;
        this->CreateNewEdgeVertex(theX - theDepthA, theY + theDepthA, 0.0f);
        this->CreateNewEdgeVertex(theX, theY, 0.0f);
        this->DefineNewEdgePolygon(ioVertexBase, 0, 2, 1, ioPolygon);
        this->DefineNewEdgePolygon(ioVertexBase, 0, 3, 2, ioPolygon);
        this->DefineNewEdgePolygon(ioVertexBase, 1, 2, 4, ioPolygon);
        this->DefineNewEdgePolygon(ioVertexBase, 2, 3, 6, ioPolygon);
        this->DefineNewEdgePolygon(ioVertexBase, 2, 6, 4, ioPolygon);
        this->DefineNewEdgePolygon(ioVertexBase, 4, 6, 5, ioPolygon);
        ioVertexBase += 7;
    }
}

// FUNCTION: LLE 0x10029613
// Extends the visible front edge strip while its skirt stays in view, then builds the front skirt out to the camera's
// rear clip depth (three vertices per edge point, four triangles per step)
void GETerrainMesh::GenerateFrontEdgePolygons(const GEViewport& inViewport, U2DPoint<long> (&ioEdge)[2],
                                              GETMPolygon*& ioPolygon, unsigned long& ioVertexBase)
{
    GE3DPoint theStart;
    GEVector theNormal;
    GE3DLine theLine;
    float theDistance;
    float theLimit;
    long theDepth;
    long theX;
    long theY;
    const GETransformation& theCamera = inViewport.GetCamera();
    theStart.SetX(theCamera.GetX());
    theStart.SetY(theCamera.GetY());
    theStart.SetZ(theCamera.GetZ());
    this->mFrontPlane.GetNormal().Scale(-1.0f, theNormal);
    theLine.SetStart(theStart);
    theLine.SetDirection(theNormal);
    if (theLine.Intersects(this->mFrontPlane, theDistance) && theDistance > 0.0f)
        theLimit = inViewport.GetRearClippingDistance() - theDistance + 1.0f;
    else
        theLimit = inViewport.GetRearClippingDistance();
    theDepth = UMFloor(theLimit);
    while (IsFrontEdgeVisible(inViewport, *this, ioEdge[0].GetX() - 1, ioEdge[0].GetY() - 1, theDepth)) {
        ioEdge[0].SetX(ioEdge[0].GetX() - 1);
        ioEdge[0].SetY(ioEdge[0].GetY() - 1);
    }
    if (this->GetIsValidTile(ioEdge[0].GetX() - 1, ioEdge[0].GetY() - 1)) {
        ioEdge[0].SetX(ioEdge[0].GetX() - 1);
        ioEdge[0].SetY(ioEdge[0].GetY() - 1);
    }
    while (IsFrontEdgeVisible(inViewport, *this, ioEdge[1].GetX() + 1, ioEdge[1].GetY() + 1, theDepth)) {
        ioEdge[1].SetX(ioEdge[1].GetX() + 1);
        ioEdge[1].SetY(ioEdge[1].GetY() + 1);
    }
    if (this->GetIsValidTile(ioEdge[1].GetX() + 1, ioEdge[1].GetY() + 1)) {
        ioEdge[1].SetX(ioEdge[1].GetX() + 1);
        ioEdge[1].SetY(ioEdge[1].GetY() + 1);
    }
    for (theX = ioEdge[0].GetX(), theY = ioEdge[0].GetY(); theX <= ioEdge[1].GetX(); theX++, theY++) {
        this->CreateNewEdgeVertex(theX, theY, this->GetZ(theX, theY));
        this->CreateNewEdgeVertex(theX - 5, theY + 5, 0.0f);
        this->CreateNewEdgeVertex(theX - theDepth, theY + theDepth, 0.0f);
        if (theX == ioEdge[0].GetX())
            continue;
        this->DefineNewEdgePolygon(ioVertexBase, 0, 1, 4, ioPolygon);
        this->DefineNewEdgePolygon(ioVertexBase, 0, 4, 3, ioPolygon);
        this->DefineNewEdgePolygon(ioVertexBase, 1, 2, 5, ioPolygon);
        this->DefineNewEdgePolygon(ioVertexBase, 1, 5, 4, ioPolygon);
        ioVertexBase += 3;
    }
    ioVertexBase += 3;
}

// FUNCTION: LLE 0x10029987
// Extends the visible left edge strip while its skirt stays in view, then builds the left skirt out to the camera's
// rear clip depth (three vertices per edge point, four triangles per step)
void GETerrainMesh::GenerateLeftEdgePolygons(const GEViewport& inViewport, U2DPoint<long> (&ioEdge)[2],
                                             GETMPolygon*& ioPolygon, unsigned long& ioVertexBase)
{
    GE3DPoint theStart;
    GEVector theNormal;
    GE3DLine theLine;
    float theDistance;
    float theLimit;
    long theDepth;
    long theX;
    long theY;
    const GETransformation& theCamera = inViewport.GetCamera();
    theStart.SetX(theCamera.GetX());
    theStart.SetY(theCamera.GetY());
    theStart.SetZ(theCamera.GetZ());
    this->mLeftPlane.GetNormal().Scale(-1.0f, theNormal);
    theLine.SetStart(theStart);
    theLine.SetDirection(theNormal);
    if (theLine.Intersects(this->mLeftPlane, theDistance) && theDistance > 0.0f)
        theLimit = inViewport.GetRearClippingDistance() - theDistance + 1.0f;
    else
        theLimit = inViewport.GetRearClippingDistance();
    theDepth = UMFloor(theLimit);
    while (IsLeftEdgeVisible(inViewport, *this, ioEdge[0].GetX() - 1, ioEdge[0].GetY() + 1, theDepth)) {
        ioEdge[0].SetX(ioEdge[0].GetX() - 1);
        ioEdge[0].SetY(ioEdge[0].GetY() + 1);
    }
    if (this->GetIsValidTile(ioEdge[0].GetX() - 1, ioEdge[0].GetY() + 1)) {
        ioEdge[0].SetX(ioEdge[0].GetX() - 1);
        ioEdge[0].SetY(ioEdge[0].GetY() + 1);
    }
    while (IsLeftEdgeVisible(inViewport, *this, ioEdge[1].GetX() + 1, ioEdge[1].GetY() - 1, theDepth)) {
        ioEdge[1].SetX(ioEdge[1].GetX() + 1);
        ioEdge[1].SetY(ioEdge[1].GetY() - 1);
    }
    if (this->GetIsValidTile(ioEdge[1].GetX() + 1, ioEdge[1].GetY() - 1)) {
        ioEdge[1].SetX(ioEdge[1].GetX() + 1);
        ioEdge[1].SetY(ioEdge[1].GetY() - 1);
    }
    for (theX = ioEdge[0].GetX(), theY = ioEdge[0].GetY(); theX <= ioEdge[1].GetX(); theX++, theY--) {
        this->CreateNewEdgeVertex(theX, theY, this->GetZ(theX, theY));
        this->CreateNewEdgeVertex(theX - 5, theY - 5, 0.0f);
        this->CreateNewEdgeVertex(theX - theDepth, theY - theDepth, 0.0f);
        if (theX == ioEdge[0].GetX())
            continue;
        this->DefineNewEdgePolygon(ioVertexBase, 0, 4, 1, ioPolygon);
        this->DefineNewEdgePolygon(ioVertexBase, 0, 3, 4, ioPolygon);
        this->DefineNewEdgePolygon(ioVertexBase, 1, 5, 2, ioPolygon);
        this->DefineNewEdgePolygon(ioVertexBase, 1, 4, 5, ioPolygon);
        ioVertexBase += 3;
    }
    ioVertexBase += 3;
}

// FUNCTION: LLE 0x10029ce9
// Extends the visible right edge strip while its skirt stays in view, then builds the right skirt out to the camera's
// rear clip depth (three vertices per edge point, four triangles per step)
void GETerrainMesh::GenerateRightEdgePolygons(const GEViewport& inViewport, U2DPoint<long> (&ioEdge)[2],
                                              GETMPolygon*& ioPolygon, unsigned long& ioVertexBase)
{
    GE3DPoint theStart;
    GEVector theNormal;
    GE3DLine theLine;
    float theDistance;
    float theLimit;
    long theDepth;
    long theX;
    long theY;
    const GETransformation& theCamera = inViewport.GetCamera();
    theStart.SetX(theCamera.GetX());
    theStart.SetY(theCamera.GetY());
    theStart.SetZ(theCamera.GetZ());
    this->mRightPlane.GetNormal().Scale(-1.0f, theNormal);
    theLine.SetStart(theStart);
    theLine.SetDirection(theNormal);
    if (theLine.Intersects(this->mRightPlane, theDistance) && theDistance > 0.0f)
        theLimit = inViewport.GetRearClippingDistance() - theDistance + 1.0f;
    else
        theLimit = inViewport.GetRearClippingDistance();
    theDepth = UMFloor(theLimit);
    while (IsRightEdgeVisible(inViewport, *this, ioEdge[0].GetX() - 1, ioEdge[0].GetY() + 1, theDepth)) {
        ioEdge[0].SetX(ioEdge[0].GetX() - 1);
        ioEdge[0].SetY(ioEdge[0].GetY() + 1);
    }
    if (this->GetIsValidTile(ioEdge[0].GetX() - 1, ioEdge[0].GetY() + 1)) {
        ioEdge[0].SetX(ioEdge[0].GetX() - 1);
        ioEdge[0].SetY(ioEdge[0].GetY() + 1);
    }
    while (IsRightEdgeVisible(inViewport, *this, ioEdge[1].GetX() + 1, ioEdge[1].GetY() - 1, theDepth)) {
        ioEdge[1].SetX(ioEdge[1].GetX() + 1);
        ioEdge[1].SetY(ioEdge[1].GetY() - 1);
    }
    if (this->GetIsValidTile(ioEdge[1].GetX() + 1, ioEdge[1].GetY() - 1)) {
        ioEdge[1].SetX(ioEdge[1].GetX() + 1);
        ioEdge[1].SetY(ioEdge[1].GetY() - 1);
    }
    for (theX = ioEdge[0].GetX(), theY = ioEdge[0].GetY(); theX <= ioEdge[1].GetX(); theX++, theY--) {
        this->CreateNewEdgeVertex(theX, theY, this->GetZ(theX, theY));
        this->CreateNewEdgeVertex(theX + 5, theY + 5, 0.0f);
        this->CreateNewEdgeVertex(theX + theDepth, theY + theDepth, 0.0f);
        if (theX == ioEdge[0].GetX())
            continue;
        this->DefineNewEdgePolygon(ioVertexBase, 0, 1, 4, ioPolygon);
        this->DefineNewEdgePolygon(ioVertexBase, 0, 4, 3, ioPolygon);
        this->DefineNewEdgePolygon(ioVertexBase, 1, 2, 5, ioPolygon);
        this->DefineNewEdgePolygon(ioVertexBase, 1, 5, 4, ioPolygon);
        ioVertexBase += 3;
    }
    ioVertexBase += 3;
}

// FUNCTION: LLE 0x1002a05d
// Returns the terrain normal at a map position, interpolated bilinearly from the four surrounding points' normals
// port: theFractionX, theInverseX are doubles: the original keeps them on the x87 stack, unrounded; so is theTopZ,
// which stands for theTop's z (x and y are stored, z never reaches memory in the original)
void GETerrainMesh::GetMeshNormal(float inX, float inY, GEVector& outNormal) const
{
    unsigned long theX = UMFloorUnsigned(inX);
    unsigned long theY = UMFloorUnsigned(inY);
    double theFractionX = inX - theX;
    float theFractionY = inY - theY;
    GETMPointRow* theRow = &this->mPointRows[theY];
    GETMPointRow* theNextRow = theRow + 1;
    GEVector* the00 = theRow->mPoints[theX - theRow->mStart].mNormal;
    GEVector* the10 = theRow->mPoints[theX - theRow->mStart + 1].mNormal;
    GEVector* the01 = theNextRow->mPoints[theX - theNextRow->mStart].mNormal;
    GEVector* the11 = theNextRow->mPoints[theX - theNextRow->mStart + 1].mNormal;
    double theInverseX = 1.0f - theFractionX;
    GEVector theBottom(the00->GetX() * theInverseX + the10->GetX() * theFractionX,
                       the00->GetY() * theInverseX + the10->GetY() * theFractionX,
                       the00->GetZ() * theInverseX + the10->GetZ() * theFractionX);
    double theTopZ = the01->GetZ() * theInverseX + the11->GetZ() * theFractionX;
    GEVector theTop(the01->GetX() * theInverseX + the11->GetX() * theFractionX,
                    the01->GetY() * theInverseX + the11->GetY() * theFractionX,
                    theTopZ);
    outNormal.SetX(theBottom.GetX() * (1.0f - theFractionY) + theTop.GetX() * theFractionY);
    outNormal.SetY(theBottom.GetY() * (1.0f - theFractionY) + theTop.GetY() * theFractionY);
    outNormal.SetZ(theBottom.GetZ() * (1.0f - theFractionY) + theTopZ * theFractionY);
}

// FUNCTION: LLE 0x1002a185
// Returns the terrain height at a map position, interpolated over the half of its tile (split along the 00-11 diagonal)
// port: the values the original keeps on the x87 stack are doubles here, and its result is returned as it was
// computed (0x1002a185): the two fractions and theT never leave the stack; the two products are stored as floats
// (`fst`) for the returned expressions but summed into theDiagonal from the stack, unrounded
// port: the00, the11 are doubles: the original keeps them on the x87 stack, unrounded
double GETerrainMesh::GetMeshZ(float inX, float inY) const
{
    unsigned long theX = UMFloorUnsigned(inX);
    unsigned long theY = UMFloorUnsigned(inY);
    double theFractionX = inX - theX;
    double theFractionY = inY - theY;
    GETMPointRow* theRow = &this->mPointRows[theY];
    float theInverseX = 1.0f - theFractionX;
    double the00 = theRow->mPoints[theX - theRow->mStart].mZ;
    float the10 = theRow->mPoints[theX - theRow->mStart + 1].mZ;
    theRow++;
    double the11 = theRow->mPoints[theX - theRow->mStart + 1].mZ;
    double theProductA = the00 * theInverseX;
    double theProductB = the11 * theFractionX;
    float theA = theProductA;
    float theB = theProductB;
    float theDiagonal = theProductB + theProductA;
    double theT;
    if (theFractionY >= theFractionX) {
        theT = (theFractionY - theFractionX) / theInverseX;
        return (theRow->mPoints[theX - theRow->mStart].mZ * theInverseX + theB) * theT +
               (1.0f - theT) * theDiagonal;
    }
    theT = theFractionY / theFractionX;
    return (the10 * theFractionX + theA) * (1.0f - theT) + theT * theDiagonal;
}

// FUNCTION: LLE 0x1002a277
// Returns the map tile where the line segment crosses a map-edge plane onto the map; else the tile closest to where
// the line meets height 0 (or to its start)
void GETerrainMesh::GetClosestTile(const GE3DLine& inLine, long& outX, long& outY) const
{
    GE3DPoint thePoint;
    float theT;
    bool theFound = false;
    if (inLine.Intersects(this->mLeftPlane, theT) && theT >= 0.0f && theT <= 1.0f) {
        inLine.GetPointAt(theT, thePoint);
        theFound = this->GetIsValidTile(UMFloorUnsigned(thePoint.GetX()), UMFloorUnsigned(thePoint.GetY()));
    } else if (inLine.Intersects(this->mRightPlane, theT) && theT >= 0.0f && theT <= 1.0f) {
        inLine.GetPointAt(theT, thePoint);
        theFound = this->GetIsValidTile(UMFloorUnsigned(thePoint.GetX()), UMFloorUnsigned(thePoint.GetY()));
    }
    if (inLine.Intersects(this->mFrontPlane, theT) && theT >= 0.0f && theT <= 1.0f && !theFound) {
        inLine.GetPointAt(theT, thePoint);
        theFound = this->GetIsValidTile(UMFloorUnsigned(thePoint.GetX()), UMFloorUnsigned(thePoint.GetY()));
    } else if (inLine.Intersects(this->mBackPlane, theT) && theT >= 0.0f && theT <= 1.0f && !theFound) {
        inLine.GetPointAt(theT, thePoint);
        theFound = this->GetIsValidTile(UMFloorUnsigned(thePoint.GetX()), UMFloorUnsigned(thePoint.GetY()));
    }
    if (theFound) {
        outX = UMFloor(thePoint.GetX());
        outY = UMFloor(thePoint.GetY());
    } else {
        if (!inLine.SolveForZ(0.0f, theT, thePoint))
            thePoint = inLine.GetStart();
        this->GetClosestTile(thePoint, outX, outY);
    }
}


// FUNCTION: LLE 0x1002a5af
// Returns the tile under a point, first moving a point outside the map onto the nearest edge planes, just inside
void GETerrainMesh::GetClosestTile(const GE3DPoint& inPoint, long& outX, long& outY) const
{
    GE3DPoint thePoint = inPoint;
    GE3DLine theLine;
    float theT;
    if (this->mLeftPlane.IsPointOnOrBelowPlane(thePoint)) {
        theLine.Define(thePoint, this->mLeftPlane.GetNormal());
        theLine.Intersects(this->mLeftPlane, theT);
        theLine.GetPointAt(theT, thePoint);
        thePoint.SetX(thePoint.GetX() + 0.001f);
        thePoint.SetY(thePoint.GetY() + 0.001f);
    } else if (this->mRightPlane.IsPointOnOrBelowPlane(thePoint)) {
        theLine.Define(thePoint, this->mRightPlane.GetNormal());
        theLine.Intersects(this->mRightPlane, theT);
        theLine.GetPointAt(theT, thePoint);
        thePoint.SetX(thePoint.GetX() - 0.001f);
        thePoint.SetY(thePoint.GetY() - 0.001f);
    }
    if (this->mFrontPlane.IsPointOnOrBelowPlane(thePoint)) {
        theLine.Define(thePoint, this->mFrontPlane.GetNormal());
        theLine.Intersects(this->mFrontPlane, theT);
        theLine.GetPointAt(theT, thePoint);
        thePoint.SetX(thePoint.GetX() + 0.001f);
        thePoint.SetY(thePoint.GetY() - 0.001f);
    } else if (this->mBackPlane.IsPointOnOrBelowPlane(thePoint)) {
        theLine.Define(thePoint, this->mBackPlane.GetNormal());
        theLine.Intersects(this->mBackPlane, theT);
        theLine.GetPointAt(theT, thePoint);
        thePoint.SetX(thePoint.GetX() - 0.001f);
        thePoint.SetY(thePoint.GetY() + 0.001f);
    }
    outX = UMFloor(thePoint.GetX());
    outY = UMFloor(thePoint.GetY());
}

// FUNCTION: LLE 0x1002a7aa
// Defines the four vertical map-edge planes (front, back, left, right) from the first and last tile rows
void GETerrainMesh::InitializePlanes()
{
    GE3DPoint thePoint;
    GEVector theNormal;
    thePoint.SetX((float)this->mTileRows[this->mTileRowCount - 1].mStart + 1.0f);
    thePoint.SetY((float)this->mTileRowCount);
    theNormal.SetY(-1.0f);
    theNormal.SetX(1.0f);
    theNormal.Normalize();
    this->mFrontPlane.Define(thePoint, theNormal);
    thePoint.SetX((float)this->mTileRows[0].mStart + 1.0f);
    thePoint.SetY(0.0f);
    theNormal.SetX(-1.0f);
    theNormal.SetY(1.0f);
    theNormal.Normalize();
    this->mBackPlane.Define(thePoint, theNormal);
    thePoint.SetX((float)this->mTileRows[0].mStart + 1.0f);
    thePoint.SetY(0.0f);
    theNormal.SetX(1.0f);
    theNormal.SetY(1.0f);
    theNormal.Normalize();
    this->mLeftPlane.Define(thePoint, theNormal);
    thePoint.SetX((float)this->mTileRows[this->mTileRowCount - 1].mStart + 1.0f);
    thePoint.SetY((float)this->mTileRowCount);
    theNormal.SetX(-1.0f);
    theNormal.SetY(-1.0f);
    theNormal.Normalize();
    this->mRightPlane.Define(thePoint, theNormal);
}


// FUNCTION: LLE 0x1002a942
// Walks the tiles under the line from its start towards its end; returns whether it hits the terrain within its length
// (outDistance = the line parameter of the first tile hit)
bool GETerrainMesh::Intersects(const GE3DLine& inLine, float& outDistance) const
{
    GE3DLine theEdge(GE3DPoint(0.0f, 0.0f, 0.0f), GEVector(0.0f, 1.0f, 0.0f));
    GE3DPoint theStart;
    GE3DPoint theEnd;
    bool theResult = false;
    long theStartX;
    long theStartY;
    long theEndX;
    long theEndY;
    long theStepX;
    long theStepY;
    float theOffset;
    long theX;
    long theY;
    long theDX;
    long theDY;
    float theT;
    float theEdgeT;
    theStart = inLine.GetStart();
    theStartX = UMFloor(theStart.GetX());
    theStartY = UMFloor(theStart.GetY());
    inLine.GetPointAt(1.0f, theEnd);
    theEndX = UMFloor(theEnd.GetX());
    theEndY = UMFloor(theEnd.GetY());
    theEndX -= theStartX;
    if (theEndX < 0)
        theEndX = -theEndX;
    theEndY -= theStartY;
    if (theEndY < 0)
        theEndY = -theEndY;
    if (inLine.GetDirection().GetX() >= 0.0f) {
        theStepX = 1;
        theOffset = 1.0f;
    } else {
        theStepX = -1;
        theOffset = 0.0f;
    }
    if (inLine.GetDirection().GetY() >= 0.0f)
        theStepY = 1;
    else
        theStepY = -1;
    theX = theStartX;
    theY = theStartY;
    while (!this->DoesLineIntersectTile(inLine, theX, theY, outDistance)) {
        theDX = theX - theStartX;
        if (theDX < 0)
            theDX = -theDX;
        theDY = theY - theStartY;
        if (theDY < 0)
            theDY = -theDY;
        if (theDX > theEndX || theDY > theEndY)
            return theResult;
        theStart.SetX((float)theX + theOffset);
        theStart.SetY((float)theY);
        theStart.SetZ(0.0f);
        theEdge.SetStart(theStart);
        if (inLine.IntersectsIn2D(theEdge, theT, theEdgeT) && theEdgeT >= -0.00001f &&
            theEdgeT <= 1.0001f)
            theX += theStepX;
        else
            theY += theStepY;
    }
    if (outDistance <= 1.0f)
        theResult = true;
    return theResult;
}

// FUNCTION: LLE 0x1002ab5d
// Adds the near and far world points (perspective or orthographic) under a normalized screen point to outPoints in 2D;
// leaves inPoint's z at 1
void GETerrainMesh::AddDenormalizedPointToList(const GEViewport& inViewport, GE3DPoint& inPoint,
                                               std::vector<U2DPoint<float> >& outPoints, bool inOrthographic)
{
    GE3DPoint theNear;
    GE3DPoint theFar;
    U2DPoint<float> thePoint;
    inPoint.SetZ(0.0f);
    if (!inOrthographic) {
        inViewport.DenormalizePerspectivePoint(inPoint, inViewport.GetFrontClippingDistance(), theNear);
        inPoint.SetZ(1.0f);
        inViewport.DenormalizePerspectivePoint(inPoint, inViewport.GetRearClippingDistance(), theFar);
    } else {
        inViewport.DenormalizeOrthographicPoint(inPoint, theNear);
        inPoint.SetZ(1.0f);
        inViewport.DenormalizeOrthographicPoint(inPoint, theFar);
    }
    thePoint.SetXY(theNear.GetX(), theNear.GetY());
    outPoints.push_back(thePoint);
    thePoint.SetXY(theFar.GetX(), theFar.GetY());
    outPoints.push_back(thePoint);
}

// FUNCTION: LLE 0x1002ac2d
// Lists the tile rows (first and last column, clipped to the map) covered by the convex hull of the volume's points,
// and returns their bounding box
void GETerrainMesh::GetTileRowsInVolume(const std::vector<GE3DPoint>& inVolume,
                                        std::vector<std::pair<long, std::pair<long, long> > >& outRows,
                                        U2DPoint<long>& outMinimum, U2DPoint<long>& outMaximum)
{
    std::map<long, std::pair<long, long> > theRows;
    U2DConvexHull<float> theHull;
    std::vector<U2DPoint<float> > thePoints;
    long theRowCount = this->mTileRowCount;
    U2DPoint<float> thePoint;
    long theMinimumX = 0x7fffffff;
    long theMinimumY = 0x7fffffff;
    std::map<long, std::pair<long, long> >::iterator theIterator;
    long theMaximumX = INT32_MIN;   // the 32-bit original's 0x80000000 (LP64: a positive long, so no row lowered it)
    long theMaximumY = INT32_MIN;
    unsigned long i;
    long theY;
    long theFirst;
    long theLast;
    long theRowStart;
    long theRowEnd;
    for (i = 0; i < inVolume.size(); i++) {
        thePoint.mX = inVolume[i].GetX();
        thePoint.mY = inVolume[i].GetY();
        thePoints.push_back(thePoint);
    }
    theHull.SetPoints(thePoints, false);
    theHull.GetScanLines(theRows);
    for (theIterator = theRows.begin(); theIterator != theRows.end() && theIterator->first < theRowCount;
         theIterator++) {
        theY = theIterator->first;
        if (theY < 0)
            continue;
        theFirst = theIterator->second.first;
        theLast = theIterator->second.second;
        theRowStart = this->mTileRows[theY].mStart;
        if (theLast < theRowStart)
            continue;
        theRowEnd = theRowStart + this->mTileRows[theY].mCount - 1;
        if (theFirst > theRowEnd)
            continue;
        theFirst = max(theFirst, theRowStart);
        theLast = min(theLast, theRowEnd);
        outRows.push_back(std::make_pair(theY, std::make_pair(theFirst, theLast)));
        theMinimumX = min(theMinimumX, theFirst);
        theMaximumX = max(theMaximumX, theLast);
        theMinimumY = min(theMinimumY, theY);
        theMaximumY = max(theMaximumY, theY);
    }
    outMinimum.mX = theMinimumX;
    outMinimum.mY = theMinimumY;
    outMaximum.mX = theMaximumX;
    outMaximum.mY = theMaximumY;
}

// FUNCTION: LLE 0x1002ae1f
// Registers a colour set and returns its id in outID; always returns 0
long GETerrainMesh::RegisterColorSet(std::vector<unsigned long>& inColorSet, unsigned long& outID)
{
    outID = this->mRegisteredColorSets.size();
    this->mRegisteredColorSets.push_back(inColorSet);
    return 0;
}

// FUNCTION: LLE 0x1002ae49
// Registers a texture set (the mesh deletes it later) and returns its id in outID; always returns 0
long GETerrainMesh::RegisterTextureSet(GETextureSet* inTextureSet, unsigned long& outID)
{
    this->NoteChangedAll();   // DEVIATION: the change journal (TakeChanges)
    outID = this->mRegisteredTextureSets.size();
    this->mRegisteredTextureSets.push_back(inTextureSet);
    return 0;
}

// FUNCTION: LLE 0x1002ae74
// Sets a map point's colour table index
void GETerrainMesh::SetColorFromColorTableIndex(unsigned long inX, unsigned long inY, unsigned char inIndex)
{
    this->NoteChanged(inX, inY);   // DEVIATION: the change journal (TakeChanges)
    this->mPointRows[inY].mPoints[inX - this->mPointRows[inY].mStart].mColorTableIndex = inIndex;
}

// FUNCTION: LLE 0x1002ae9b
// Sets a map point's colour from the colour set, picked by the fractal noise at the point
void GETerrainMesh::SetColorSet(unsigned long inX, unsigned long inY, unsigned long inColorSetID)
{
    this->NoteChanged(inX, inY);   // DEVIATION: the change journal (TakeChanges)
    GETMPointRow& theRow = this->mPointRows[inY];
    unsigned long theCount = this->mRegisteredColorSets[inColorSetID].size();
    long theIndex = UMFloatToLong(this->mFractal->GetValue(inX & 63, inY & 63) * ((float)theCount - 1.0f));
    theRow.mPoints[inX - theRow.mStart].mColorTableIndex =
        (unsigned char)this->mRegisteredColorSets[inColorSetID][theIndex];
}

// FUNCTION: LLE 0x1002af33
// Sets a map point's colour from the water colour set by its scaled depth, clamped to the last entry
// port: theHeight is a double: the original keeps it on the x87 stack, unrounded
void GETerrainMesh::SetWaterColorSet(unsigned long inX, unsigned long inY)
{
    GETMPointRow& theRow = this->mPointRows[inY];
    unsigned long theSize = this->mRegisteredColorSets[this->mWaterColorSetID].size();
    double theHeight = this->mWaterTextureScale * theRow.mPoints[inX - theRow.mStart].mZ;
    unsigned long theIndex = (unsigned long)(theHeight * (theSize - 1));
    if (theIndex >= this->mRegisteredColorSets[this->mWaterColorSetID].size())
        theIndex = this->mRegisteredColorSets[this->mWaterColorSetID].size() - 1;
    theRow.mPoints[inX - theRow.mStart].mColorTableIndex = (unsigned char)this->mRegisteredColorSets[this->mWaterColorSetID][theIndex];
}

// FUNCTION: LLE 0x1002afc9
// Copies up to 256 colours into the colour table and fills the rest with white
void GETerrainMesh::SetColorTable(std::vector<GEColor>& inColorTable)
{
    this->NoteChangedAll();   // DEVIATION: the change journal (TakeChanges)
    unsigned long theCount = min(256, inColorTable.size());
    unsigned long i;
    for (i = 0; i < theCount; i++)
        this->mColorTable[i] = inColorTable[i];
    for (; i < 256; i++)
        this->mColorTable[i] = GEColor(1.0f, 1.0f, 1.0f);
}

// FUNCTION: LLE 0x1002b079
// Sets the water texture set, colour set, animation period and texture scale; rebuilds the animation materials,
// randomises the 33x33 water texture grid and recolours every underwater point
void GETerrainMesh::SetGlobalWaterState(unsigned long inWaterSetID, unsigned long inColorSetID,
                                        unsigned long inAnimationPeriod, float inTextureScale)
{
    this->NoteChangedAll();   // DEVIATION: the change journal (TakeChanges)
    URandom theRandom;
    GETMMaterial theMaterial;
    GETextureSet* theTextureSet;
    unsigned long theWidth;
    unsigned long theHeight;
    unsigned long i;
    unsigned long j;
    long theCount;
    long theIndex;
    this->mGlobalWaterSetID = inWaterSetID;
    this->mWaterColorSetID = inColorSetID;
    this->mWaterTextureScale = 1.0f / inTextureScale;
    this->mWaterAnimationPeriod = inAnimationPeriod;
    theTextureSet = this->mRegisteredTextureSets[inWaterSetID];
    theWidth = theTextureSet->GetNumTexturesInWidth();
    theHeight = theTextureSet->GetNumTexturesInHeight();
    this->mWaterAnimationMaterialList.clear();
    for (i = 0; i < theWidth; i++) {
        for (j = 0; j < theHeight; j++) {
            theMaterial.mTexture = theTextureSet->GetTexture(i, j);
            this->mWaterAnimationMaterialList.push_back(theMaterial);
        }
    }
    theCount = theHeight * theWidth - 1;
    for (i = 0; i < 33; i++) {
        for (j = 0; j < 33; j++) {
            theIndex = UMFloatToLong(theRandom.Generate() * (float)(theCount + 1));
            if (theIndex == theCount + 1)
                theIndex = theCount;
            this->mWaterTextureIndices[i][j] = theIndex;
        }
    }
    for (j = 0; j < this->mPointRowCount; j++) {
        for (i = 0; i < this->mPointRows[j].mCount; i++) {
            if (this->mPointRows[j].mPoints[i].mZ < 0.0f)
                this->SetWaterColorSet(this->mPointRows[j].mStart + i, j);
        }
    }
}

// FUNCTION: LLE 0x1002b232
// Returns whether the line hits either triangle of a map tile, with outDistance the line parameter of the hit;
// false off the map
// port: theX, theDeterminant, theInverse are doubles: the original keeps them on the x87 stack, unrounded
bool GETerrainMesh::DoesLineIntersectTile(const GE3DLine& inLine, unsigned long inX, unsigned long inY,
                                          float& outDistance) const
{
    GE3DPlane thePlane;
    GEVector theEdgeA;
    GEVector theEdgeB;
    GEVector theNormal;
    GE3DPoint thePoint;
    GE3DPoint theHit;
    GE3DPoint theQ;
    GE3DPoint theR;
    GEVector theE1;
    GEVector theE2;
    bool theResult = false;
    GETMPointRow& theRow = this->mPointRows[inY];
    double theX = (float)inX;
    float theY = (float)inY;
    float theNextX;
    float theNextY;
    double theDeterminant;
    double theInverse;
    float theU;
    unsigned long i;
    if (!this->GetIsValidTile(inX, inY))
        return theResult;
    thePoint.SetX(theX);
    thePoint.SetY(theY);
    thePoint.SetZ(theRow.mPoints[inX - theRow.mStart].mZ);
    theQ.SetX(theX);
    theNextY = theY + 1.0f;
    theQ.SetY(theNextY);
    theQ.SetZ(this->mPointRows[inY + 1].mPoints[inX - this->mPointRows[inY + 1].mStart].mZ);
    theNextX = theX + 1.0f;
    theR.SetX(theNextX);
    theR.SetY(theY);
    theR.SetZ(theRow.mPoints[inX - theRow.mStart + 1].mZ);
    for (i = 0; i < 2; i++) {
        theEdgeA.SetX(thePoint.GetX() - theQ.GetX());
        theEdgeA.SetY(thePoint.GetY() - theQ.GetY());
        theEdgeA.SetZ(thePoint.GetZ() - theQ.GetZ());
        theEdgeB.SetX(theQ.GetX() - theR.GetX());
        theEdgeB.SetY(theQ.GetY() - theR.GetY());
        theEdgeB.SetZ(theQ.GetZ() - theR.GetZ());
        theEdgeB.CrossProduct(theEdgeA, theNormal);
        thePlane.Define(thePoint, theNormal);
        theResult = inLine.Intersects(thePlane, outDistance);
        if (theResult) {
            inLine.GetPointAt(outDistance, theHit);
            theE1.SetX(theR.GetX() - theQ.GetX());
            theE1.SetY(theR.GetY() - theQ.GetY());
            // port: the y difference is rounded to float here and in theU: the original spills it to a float slot
            // (fstp) and reloads it for both products, while the x difference stays on the x87 stack
            theDeterminant = theE1.GetY() * (theHit.GetX() - thePoint.GetX()) -
                             (float)(theHit.GetY() - thePoint.GetY()) * theE1.GetX();
            if (theDeterminant == 0.0f) {
                if (thePoint.GetX() != theHit.GetX() || thePoint.GetY() != theHit.GetY() ||
                    thePoint.GetZ() != theHit.GetZ())
                    theResult = false;
                if (theResult)
                    return theResult;
            } else {
                theInverse = 1.0f / theDeterminant;
                theE2.SetX(thePoint.GetX() - theQ.GetX());
                theE2.SetY(thePoint.GetY() - theQ.GetY());
                theU = (theE2.GetY() * (theHit.GetX() - thePoint.GetX()) -
                        (float)(theHit.GetY() - thePoint.GetY()) * theE2.GetX()) * theInverse;
                if ((theE2.GetY() * theE1.GetX() - theE1.GetY() * theE2.GetX()) * theInverse >= 0.99999f &&
                    theU >= -0.00001f && theU <= 1.0001f)
                    return true;
                theResult = false;
            }
        }
        thePoint.SetY(theNextY);
        thePoint.SetZ(theQ.GetZ());
        theQ.SetX(theNextX);
        theQ.SetY(theNextY);
        theQ.SetZ(this->mPointRows[inY + 1].mPoints[inX - this->mPointRows[inY + 1].mStart + 1].mZ);
    }
    return theResult;
}


// FUNCTION: LLE 0x1002b507
// Sets each visible point's fog visibility from its four tiles' viewer counts (0.125 for one, 0.25 for more; 1 when
// inAllVisible) and recomputes the visible water and space shares
// DEVIATION (AoC as a mod): Art of Conquest's text, in both games (Empire Earth's Low-Level Engine.dll 0x1003c9f2):
// the visible space share too (no tile of the base game is a space tile: 0)
void GETerrainMesh::UpdateFogOfWar(bool inAllVisible)
{
    float theWaterTotal = 0.0f;
    float theSpaceTotal = 0.0f;
    unsigned long theEndX = this->mVisibleTileWidth + 2 + this->mVisibleBottomLeftX;
    unsigned long theEndY = this->mVisibleTileHeight + 2 + this->mVisibleBottomLeftY;
    unsigned long theX;
    unsigned long theY;
    unsigned long i;
    unsigned long j;
    float theValue;
    long theCount;
    GETMTile* theRow;
    GETMTile* thePreviousRow;
    // DEVIATION (speed): the fog of war is left as it is while nothing it is worked out from changed: the sight counts
    // (GetSightSerial), the visible points (UpdateVisibleTerrain), the ground (GetChangeSerial: its water, its space
    // tiles) and inAllVisible. The original worked it out again at every frame
    unsigned long theSightSerial = this->GetSightSerial();
    unsigned long theChangeSerial = this->mChangeSerial;
    if (this->mFogKept && this->mFogAllVisible == inAllVisible && this->mFogSightSerial == theSightSerial &&
        this->mFogVisibleSerial == this->mVisibleSerial && this->mFogChangeSerial == theChangeSerial)
        return;
    this->mFogKept = true;
    this->mFogAllVisible = inAllVisible;
    this->mFogSightSerial = theSightSerial;
    this->mFogVisibleSerial = this->mVisibleSerial;
    this->mFogChangeSerial = theChangeSerial;
    if (this->mVisibleTileRows.size() == 0)
        return;
    if (!inAllVisible) {
        for (theY = this->mVisibleBottomLeftY, j = 0; theY < theEndY; theY++, j++) {
            // port: the loop runs a row past the view on each side, so at the map's bottom and top edges theY - 1
            // and theY leave mTileRows (row -1, row mTileRowCount + 1). The original read those row headers past
            // its array, harmless on 32-bit Windows; only rows that exist are looked up now (every tile read below is
            // behind GetIsValidTile, which rejects the others)
            thePreviousRow = theY - 1 < this->mTileRowCount
                ? this->mTileRows[theY - 1].mTiles - this->mTileRows[theY - 1].mStart : NULL;
            theRow = theY < this->mTileRowCount ? this->mTileRows[theY].mTiles - this->mTileRows[theY].mStart : NULL;
            for (theX = this->mVisibleBottomLeftX, i = 0; theX < theEndX; theX++, i++) {
                if (!this->mTerrainPointVisibility[i][j])
                    continue;
                if (this->GetIsValidTile(theX - 1, theY)) {
                    theCount = theRow[theX - 1].mReferenceCount;
                    if (theCount > 1)
                        theValue = 0.25f;
                    else if (theCount == 1)
                        theValue = 0.125f;
                    else
                        theValue = 0.0f;
                } else
                    theValue = 0.0f;
                if (this->GetIsValidTile(theX, theY)) {
                    theCount = theRow[theX].mReferenceCount;
                    if (theCount > 1)
                        theValue += 0.25f;
                    else if (theCount == 1)
                        theValue += 0.125f;
                }
                if (this->GetIsValidTile(theX - 1, theY - 1)) {
                    theCount = thePreviousRow[theX - 1].mReferenceCount;
                    if (theCount > 1)
                        theValue += 0.25f;
                    else if (theCount == 1)
                        theValue += 0.125f;
                }
                if (this->GetIsValidTile(theX, theY - 1)) {
                    theCount = thePreviousRow[theX].mReferenceCount;
                    if (theCount > 1)
                        theValue += 0.25f;
                    else if (theCount == 1)
                        theValue += 0.125f;
                }
                this->mTerrainRenderVertices[i][j].mVisibility = theValue;
                if (this->mWaterPointVisibility[i][j]) {
                    this->mWaterRenderVertices[i][j].mVisibility = theValue;
                    theWaterTotal += theValue;
                }
                if (this->GetIsSpaceTile(theX, theY))
                    theSpaceTotal += theValue;
            }
        }
    } else {
        for (theY = this->mVisibleBottomLeftY, j = 0; theY < theEndY; theY++, j++) {
            for (theX = this->mVisibleBottomLeftX, i = 0; theX < theEndX; theX++, i++) {
                if (!this->mTerrainPointVisibility[i][j])
                    continue;
                this->mTerrainRenderVertices[i][j].mVisibility = 1.0f;
                if (this->mWaterPointVisibility[i][j]) {
                    this->mWaterRenderVertices[i][j].mVisibility = 1.0f;
                    theWaterTotal += 1.0f;
                }
                if (this->GetIsSpaceTile(theX, theY))
                    theSpaceTotal += 1.0f;
            }
        }
    }
    if (this->mNumVisibleTiles != 0) {
        this->mVisibleWaterTilePercentage = theWaterTotal / (float)this->mNumVisibleTiles;
        this->mVisibleSpaceTilePercentage = theSpaceTotal / (float)this->mNumVisibleTiles;
    } else {
        this->mVisibleWaterTilePercentage = 0.0f;
        this->mVisibleSpaceTilePercentage = 0.0f;
    }
}

#ifndef EE_AOC   // Art of Conquest: Low-Level Engine/Graphics Engine/GETerrainMesh.cpp
// Returns how many water materials are drawn this frame (an inline member, DX7HRDisplay.dll 0x1000651c)
// DEVIATION (AoC as a mod): opened for override: an expansion draws its water from a list of its own (Art of
// Conquest: the copy its terrain blend fills); the exe's terrain drawing reads it through this
EE_OVERRIDABLE(presentation)
unsigned long GETerrainMesh::GetWaterMaterialCount() const
{
    return this->mWaterAnimationMaterialList.size();
}
#endif   // EE_AOC

#ifndef EE_AOC   // Art of Conquest: Low-Level Engine/Graphics Engine/GETerrainMesh.cpp
// Returns the water materials drawn this frame (an inline member, DX7HRDisplay.dll 0x1000a23c)
// DEVIATION (AoC as a mod): opened for override: an expansion draws its water from a list of its own (Art of
// Conquest: the copy its terrain blend fills and sizes); the exe's DrawWater and TransformToCamera read it through this
EE_OVERRIDABLE(presentation)
std::vector<GETerrainMesh::GETMMaterial>& GETerrainMesh::GetWaterMaterialList()
{
    return this->mWaterAnimationMaterialList;
}
#endif   // EE_AOC

EE_BASE_ONLY(static unsigned long sWaterElapsedTime;)   // 0x1010b1e0
EE_BASE_ONLY(static unsigned long sWaterLastTime;)      // 0x1010b1e4

#ifndef EE_AOC   // Art of Conquest: Low-Level Engine/Graphics Engine/GETerrainMesh.cpp
// FUNCTION: EELLE 0x1003cca1
// Advances the water animation by the whole periods elapsed since the last step and points every water material at
// its new frame
// DEVIATION (AoC as a mod): opened for override: an expansion animates its own water materials (Art of Conquest: the
// list its terrain blend fills)
EE_OVERRIDABLE(presentation)
void GETerrainMesh::UpdateWaterAnimation()
{
    unsigned long theFrameCount = this->mWaterAnimationMaterialList.size();
    GETextureSet* theTextureSet = this->mRegisteredTextureSets[this->mGlobalWaterSetID];
    unsigned long theFrames;
    unsigned long i;
    GETexture* theTexture;
    sWaterElapsedTime = TMGetTime() - sWaterLastTime;
    if (!(sWaterElapsedTime >= this->mWaterAnimationPeriod))
        return;
    theFrames = sWaterElapsedTime / this->mWaterAnimationPeriod;
    this->mWaterAnimationFrame = (this->mWaterAnimationFrame + theFrames) % theFrameCount;
    sWaterLastTime += this->mWaterAnimationPeriod * theFrames;
    for (i = 0; i < theFrameCount; i++) {
        theTexture = theTextureSet->GetTexture((this->mWaterAnimationFrame + i) % theFrameCount, 1);
        this->mWaterAnimationMaterialList[i].mTexture = theTexture;
    }
}
#endif   // EE_AOC

// FUNCTION: LLE 0x1002bd08
// Adds a tile's terrain triangles with a material: one on the left or right map edge, else two, minus the one cut by
// the top or bottom map edge
void GETerrainMesh::AddTilePolys(int inX, int inY, GETMQuad& inQuad, GETMPolygon*& ioPolygon, unsigned long inMaterial)
{
    if (this->GetIsRightEdgeTile(inX, inY)) {
        ioPolygon->mVertices[0] = inQuad.mVertices[2];
        ioPolygon->mVertices[1] = inQuad.mVertices[1];
        ioPolygon->mVertices[2] = inQuad.mVertices[3];
        ioPolygon->mUV[0] = inQuad.mUV[2];
        ioPolygon->mUV[1] = inQuad.mUV[1];
        ioPolygon->mUV[2] = inQuad.mUV[3];
        ioPolygon->mAlpha[0] = inQuad.mAlpha[2];
        ioPolygon->mAlpha[1] = inQuad.mAlpha[1];
        ioPolygon->mAlpha[2] = inQuad.mAlpha[3];
        this->mTerrainMaterialList[inMaterial].mPolygons.push_back(ioPolygon);
        ioPolygon++;
        this->mVisiblePolyCount++;
    } else if (this->GetIsLeftEdgeTile(inX, inY)) {
        ioPolygon->mVertices[0] = inQuad.mVertices[1];
        ioPolygon->mVertices[1] = inQuad.mVertices[0];
        ioPolygon->mVertices[2] = inQuad.mVertices[3];
        ioPolygon->mUV[0] = inQuad.mUV[1];
        ioPolygon->mUV[1] = inQuad.mUV[0];
        ioPolygon->mUV[2] = inQuad.mUV[3];
        ioPolygon->mAlpha[0] = inQuad.mAlpha[1];
        ioPolygon->mAlpha[1] = inQuad.mAlpha[0];
        ioPolygon->mAlpha[2] = inQuad.mAlpha[3];
        this->mTerrainMaterialList[inMaterial].mPolygons.push_back(ioPolygon);
        ioPolygon++;
        this->mVisiblePolyCount++;
    } else {
        if (!this->GetIsTopEdgeTile(inX, inY)) {
            ioPolygon->mVertices[0] = inQuad.mVertices[2];
            ioPolygon->mVertices[1] = inQuad.mVertices[1];
            ioPolygon->mVertices[2] = inQuad.mVertices[0];
            ioPolygon->mUV[0] = inQuad.mUV[2];
            ioPolygon->mUV[1] = inQuad.mUV[1];
            ioPolygon->mUV[2] = inQuad.mUV[0];
            ioPolygon->mAlpha[0] = inQuad.mAlpha[2];
            ioPolygon->mAlpha[1] = inQuad.mAlpha[1];
            ioPolygon->mAlpha[2] = inQuad.mAlpha[0];
            this->mTerrainMaterialList[inMaterial].mPolygons.push_back(ioPolygon);
            ioPolygon++;
            this->mVisiblePolyCount++;
        }
        if (this->GetIsBottomEdgeTile(inX, inY))
            return;
        ioPolygon->mVertices[0] = inQuad.mVertices[2];
        ioPolygon->mVertices[1] = inQuad.mVertices[0];
        ioPolygon->mVertices[2] = inQuad.mVertices[3];
        ioPolygon->mUV[0] = inQuad.mUV[2];
        ioPolygon->mUV[1] = inQuad.mUV[0];
        ioPolygon->mUV[2] = inQuad.mUV[3];
        ioPolygon->mAlpha[0] = inQuad.mAlpha[2];
        ioPolygon->mAlpha[1] = inQuad.mAlpha[0];
        ioPolygon->mAlpha[2] = inQuad.mAlpha[3];
        this->mTerrainMaterialList[inMaterial].mPolygons.push_back(ioPolygon);
        ioPolygon++;
        this->mVisiblePolyCount++;
    }
}

#ifndef EE_AOC   // Art of Conquest: Low-Level Engine/Graphics Engine/GETerrainMesh.cpp
// (in place in UpdateVisibleTerrain, 0x1003eed1)
// Adds a tile's water triangles with a water material: one on the left or right map edge, else two, minus the one cut
// by the top or bottom map edge
// DEVIATION (AoC as a mod): opened for override: an expansion files the water's triangles in its own list (Art of
// Conquest: the list its terrain drawing reads)
EE_OVERRIDABLE(presentation)
void GETerrainMesh::AddWaterPolys(int inX, int inY, GETMQuad& inQuad, GETMPolygon*& ioPolygon, unsigned long inMaterial)
{
    if (this->GetIsRightEdgeTile(inX, inY)) {
        ioPolygon->mVertices[0] = inQuad.mVertices[2];
        ioPolygon->mVertices[1] = inQuad.mVertices[1];
        ioPolygon->mVertices[2] = inQuad.mVertices[3];
        ioPolygon->mUV[0] = inQuad.mUV[2];
        ioPolygon->mUV[1] = inQuad.mUV[1];
        ioPolygon->mUV[2] = inQuad.mUV[3];
        ioPolygon->mAlpha[0] = inQuad.mAlpha[2];
        ioPolygon->mAlpha[1] = inQuad.mAlpha[1];
        ioPolygon->mAlpha[2] = inQuad.mAlpha[3];
        this->mWaterAnimationMaterialList[inMaterial].mPolygons.push_back(ioPolygon);
        ioPolygon++;
        this->mVisiblePolyCount++;
    } else if (this->GetIsLeftEdgeTile(inX, inY)) {
        ioPolygon->mVertices[0] = inQuad.mVertices[1];
        ioPolygon->mVertices[1] = inQuad.mVertices[0];
        ioPolygon->mVertices[2] = inQuad.mVertices[3];
        ioPolygon->mUV[0] = inQuad.mUV[1];
        ioPolygon->mUV[1] = inQuad.mUV[0];
        ioPolygon->mUV[2] = inQuad.mUV[3];
        ioPolygon->mAlpha[0] = inQuad.mAlpha[1];
        ioPolygon->mAlpha[1] = inQuad.mAlpha[0];
        ioPolygon->mAlpha[2] = inQuad.mAlpha[3];
        this->mWaterAnimationMaterialList[inMaterial].mPolygons.push_back(ioPolygon);
        ioPolygon++;
        this->mVisiblePolyCount++;
    } else {
        if (!this->GetIsTopEdgeTile(inX, inY)) {
            ioPolygon->mVertices[0] = inQuad.mVertices[2];
            ioPolygon->mVertices[1] = inQuad.mVertices[1];
            ioPolygon->mVertices[2] = inQuad.mVertices[0];
            ioPolygon->mUV[0] = inQuad.mUV[2];
            ioPolygon->mUV[1] = inQuad.mUV[1];
            ioPolygon->mUV[2] = inQuad.mUV[0];
            ioPolygon->mAlpha[0] = inQuad.mAlpha[2];
            ioPolygon->mAlpha[1] = inQuad.mAlpha[1];
            ioPolygon->mAlpha[2] = inQuad.mAlpha[0];
            this->mWaterAnimationMaterialList[inMaterial].mPolygons.push_back(ioPolygon);
            ioPolygon++;
            this->mVisiblePolyCount++;
        }
        if (this->GetIsBottomEdgeTile(inX, inY))
            return;
        ioPolygon->mVertices[0] = inQuad.mVertices[2];
        ioPolygon->mVertices[1] = inQuad.mVertices[0];
        ioPolygon->mVertices[2] = inQuad.mVertices[3];
        ioPolygon->mUV[0] = inQuad.mUV[2];
        ioPolygon->mUV[1] = inQuad.mUV[0];
        ioPolygon->mUV[2] = inQuad.mUV[3];
        ioPolygon->mAlpha[0] = inQuad.mAlpha[2];
        ioPolygon->mAlpha[1] = inQuad.mAlpha[0];
        ioPolygon->mAlpha[2] = inQuad.mAlpha[3];
        this->mWaterAnimationMaterialList[inMaterial].mPolygons.push_back(ioPolygon);
        ioPolygon++;
        this->mVisiblePolyCount++;
    }
}
#endif   // EE_AOC

// The map-edge strips UpdateVisibleTerrain found visible this frame ([0] first, [1] last tile) and whether each
// edge was seen at all (provisional names).
EE_BASE_ONLY(static U2DPoint<long> sFrontEdge[2];)
EE_BASE_ONLY(static U2DPoint<long> sBackEdge[2];)
EE_BASE_ONLY(static U2DPoint<long> sLeftEdge[2];)
EE_BASE_ONLY(static U2DPoint<long> sRightEdge[2];)
EE_BASE_ONLY(static bool sHasFrontEdge;)
EE_BASE_ONLY(static bool sHasBackEdge;)
EE_BASE_ONLY(static bool sHasLeftEdge;)
EE_BASE_ONLY(static bool sHasRightEdge;)

#ifndef EE_AOC   // Art of Conquest: Low-Level Engine/Graphics Engine/GETerrainMesh.cpp
// NO MARK (AoC as a mod): an inline helper: no mark fits an inline function; Art of Conquest's comes from its tree
//   with the marked text that uses it
// (in place in UpdateVisibleTerrain, with a tile's first triangles)
// Grows the visible map-edge strip the tile (inX, inY) lies on (right, left, else front and/or back)
inline void TrackVisibleEdges(const GETerrainMesh& inMesh, long inX, long inY)
{
    if (inMesh.GetIsRightEdgeTile(inX, inY)) {
        if (sHasRightEdge) {
            if (inX < sRightEdge[0].mX) {
                sRightEdge[0].mX = inX;
                sRightEdge[0].mY = inY + 1;
            }
            if (inX + 1 > sRightEdge[1].mX) {
                sRightEdge[1].mX = inX + 1;
                sRightEdge[1].mY = inY;
            }
        } else {
            sRightEdge[0].mX = inX;
            sRightEdge[0].mY = inY + 1;
            sRightEdge[1].mX = inX + 1;
            sRightEdge[1].mY = inY;
            sHasRightEdge = true;
        }
    } else if (inMesh.GetIsLeftEdgeTile(inX, inY)) {
        if (sHasLeftEdge) {
            if (inX < sLeftEdge[0].mX) {
                sLeftEdge[0].mX = inX;
                sLeftEdge[0].mY = inY + 1;
            }
            if (inX + 1 > sLeftEdge[1].mX) {
                sLeftEdge[1].mX = inX + 1;
                sLeftEdge[1].mY = inY;
            }
        } else {
            sLeftEdge[0].mX = inX;
            sLeftEdge[0].mY = inY + 1;
            sLeftEdge[1].mX = inX + 1;
            sLeftEdge[1].mY = inY;
            sHasLeftEdge = true;
        }
    } else {
        if (inMesh.GetIsTopEdgeTile(inX, inY)) {
            if (sHasFrontEdge) {
                if (inX < sFrontEdge[0].mX) {
                    sFrontEdge[0].mX = inX;
                    sFrontEdge[0].mY = inY;
                }
                if (inX + 1 > sFrontEdge[1].mX) {
                    sFrontEdge[1].mX = inX + 1;
                    sFrontEdge[1].mY = inY + 1;
                }
            } else {
                sFrontEdge[1].mX = inX + 1;
                sFrontEdge[0].mX = inX;
                sFrontEdge[0].mY = inY;
                sFrontEdge[1].mY = inY + 1;
                sHasFrontEdge = true;
            }
        }
        if (inMesh.GetIsBottomEdgeTile(inX, inY)) {
            if (sHasBackEdge) {
                if (inX < sBackEdge[0].mX) {
                    sBackEdge[0].mX = inX;
                    sBackEdge[0].mY = inY;
                }
                if (inX + 1 > sBackEdge[1].mX) {
                    sBackEdge[1].mX = inX + 1;
                    sBackEdge[1].mY = inY + 1;
                }
            } else {
                sBackEdge[0].mX = inX;
                sBackEdge[1].mX = inX + 1;
                sBackEdge[0].mY = inY;
                sBackEdge[1].mY = inY + 1;
                sHasBackEdge = true;
            }
        }
    }
}
#endif   // EE_AOC

// DEVIATION: not in the original. The triangles a tile has besides its textures: none in Empire Earth. Opened for
// override: an expansion lays more on its tiles (Art of Conquest: a space tile's fog, shoreline and cliff face)
#ifndef EE_AOC   // Art of Conquest: Low-Level Engine/Graphics Engine/GETerrainMesh.cpp
EE_OVERRIDABLE(presentation)
unsigned long GETerrainMesh::GetTileFaces(long inX, long inY, GETMTileFace (&outFaces)[kMaximumTileFaces])
{
    return 0;
}
#endif   // EE_AOC

// DEVIATION: not in the original. The textures a tile is drawn with, the original's rule that stood in
// UpdateVisibleTerrain (which calls it): the tile's own texture, and the textures the left, the lower left and the
// lower tile's sets have here when their set is another; the lowest of them lies under the others, opaque, and each
// other is laid once over it with every corner that has it. Returns the passes, lowest first. Opened for override: an
// expansion lays its tiles its own way (Art of Conquest: the four tiles round the point, each texture whole on the
// tile)
#ifndef EE_AOC   // Art of Conquest: Low-Level Engine/Graphics Engine/GETerrainMesh.cpp
EE_OVERRIDABLE(presentation)
unsigned long GETerrainMesh::GetTilePasses(long inX, long inY, GETMTilePass (&outPasses)[5])
{
    GETexture* theTextures[5];
    GETextureSet* theSets[5];
    float theAlphas[5][4];
    bool theIsDrawn[5];
    bool theIsLeftSame;
    bool theIsDiagonalSame;
    bool theIsDownSame;
    unsigned long theOwnSetID;
    unsigned long theSetID;
    unsigned long theCount = 0;
    theOwnSetID = this->GetTile(inX, inY)->mTextureSetID;
    theSets[1] = this->mRegisteredTextureSets[theOwnSetID];
    theTextures[1] = theSets[1]->GetTexture(inX, inY);
    theSets[0] = theSets[1];
    theTextures[0] = theTextures[1];
    theSets[2] = theSets[1];
    theTextures[2] = theTextures[1];
    theIsLeftSame = true;
    if (this->GetIsValidTile(inX - 1, inY)) {
        theSetID = this->GetTile(inX - 1, inY)->mTextureSetID;
        if (theSetID != theOwnSetID) {
            theSets[2] = this->mRegisteredTextureSets[theSetID];
            theTextures[2] = theSets[2]->GetTexture(inX, inY);
            theIsLeftSame = false;
            if (theTextures[2] < theTextures[0]) {
                theTextures[0] = theTextures[2];
                theSets[0] = theSets[2];
            }
        }
    }
    theSets[3] = theSets[1];
    theTextures[3] = theTextures[1];
    theIsDiagonalSame = true;
    if (this->GetIsValidTile(inX - 1, inY - 1)) {
        theSetID = this->GetTile(inX - 1, inY - 1)->mTextureSetID;
        if (theSetID != theOwnSetID) {
            theSets[3] = this->mRegisteredTextureSets[theSetID];
            theTextures[3] = theSets[3]->GetTexture(inX, inY);
            theIsDiagonalSame = false;
            if (theTextures[3] < theTextures[0]) {
                theTextures[0] = theTextures[3];
                theSets[0] = theSets[3];
            }
        }
    }
    theSets[4] = theSets[1];
    theTextures[4] = theTextures[1];
    theIsDownSame = true;
    if (this->GetIsValidTile(inX, inY - 1)) {
        theSetID = this->GetTile(inX, inY - 1)->mTextureSetID;
        if (theSetID != theOwnSetID) {
            theSets[4] = this->mRegisteredTextureSets[theSetID];
            theTextures[4] = theSets[4]->GetTexture(inX, inY);
            theIsDownSame = false;
            if (theTextures[4] < theTextures[0]) {
                theTextures[0] = theTextures[4];
                theSets[0] = theSets[4];
            }
        }
    }
    // Each pass's opacity at the tile's corners (far, left, near, right: the own, the left, the lower left
    // and the lower tile's corner); a texture is drawn once, with every corner that has it
    theIsDrawn[0] = true;
    theAlphas[0][0] = 1.0f;
    theAlphas[0][1] = 1.0f;
    theAlphas[0][2] = 1.0f;
    theAlphas[0][3] = 1.0f;
    theIsDrawn[1] = theTextures[1] != theTextures[0];
    if (theIsDrawn[1]) {
        theAlphas[1][0] = 1.0f;
        theAlphas[1][1] = theTextures[2] == theTextures[1] ? 1.0f : 0.0f;
        theAlphas[1][2] = theTextures[3] == theTextures[1] ? 1.0f : 0.0f;
        theAlphas[1][3] = theTextures[4] == theTextures[1] ? 1.0f : 0.0f;
        if (theTextures[2] == theTextures[1])
            theIsLeftSame = true;
        if (theTextures[3] == theTextures[1])
            theIsDiagonalSame = true;
        if (theTextures[4] == theTextures[1])
            theIsDownSame = true;
    }
    theIsDrawn[2] = theTextures[2] != theTextures[0] && !theIsLeftSame;
    if (theIsDrawn[2]) {
        theAlphas[2][0] = 0.0f;
        theAlphas[2][1] = 1.0f;
        theAlphas[2][2] = theTextures[3] == theTextures[2] ? 1.0f : 0.0f;
        theAlphas[2][3] = theTextures[4] == theTextures[2] ? 1.0f : 0.0f;
        if (theTextures[3] == theTextures[2])
            theIsDiagonalSame = true;
        if (theTextures[4] == theTextures[2])
            theIsDownSame = true;
    }
    theIsDrawn[3] = theTextures[3] != theTextures[0] && !theIsDiagonalSame;
    if (theIsDrawn[3]) {
        theAlphas[3][0] = 0.0f;
        theAlphas[3][1] = 0.0f;
        theAlphas[3][2] = 1.0f;
        theAlphas[3][3] = theTextures[4] == theTextures[3] ? 1.0f : 0.0f;
        if (theTextures[4] == theTextures[3])
            theIsDownSame = true;
    }
    theIsDrawn[4] = theTextures[4] != theTextures[0] && !theIsDownSame;
    if (theIsDrawn[4]) {
        theAlphas[4][0] = 0.0f;
        theAlphas[4][1] = 0.0f;
        theAlphas[4][2] = 0.0f;
        theAlphas[4][3] = 1.0f;
    }
    for (int k = 0; k < 5; k++) {
        if (!theIsDrawn[k])
            continue;
        GETMTilePass& thePass = outPasses[theCount++];
        thePass.mTexture = theTextures[k];
        // The tile's place in the texture: a far edge that falls on the next texture's start is this one's end
        theSets[k]->GetTextureCoordinate(inX, inY, thePass.mUV[2]);
        theSets[k]->GetTextureCoordinate(inX, inY + 1, thePass.mUV[1]);
        theSets[k]->GetTextureCoordinate(inX + 1, inY, thePass.mUV[3]);
        theSets[k]->GetTextureCoordinate(inX + 1, inY + 1, thePass.mUV[0]);
        if (thePass.mUV[1].GetV() == 0.0f) {
            thePass.mUV[1].SetV(1.0f);
            thePass.mUV[0].SetV(1.0f);
        }
        if (thePass.mUV[3].GetU() == 0.0f) {
            thePass.mUV[3].SetU(1.0f);
            thePass.mUV[0].SetU(1.0f);
        }
        thePass.mAlpha[0] = theAlphas[k][0];
        thePass.mAlpha[1] = theAlphas[k][1];
        thePass.mAlpha[2] = theAlphas[k][2];
        thePass.mAlpha[3] = theAlphas[k][3];
    }
    return theCount;
}
#endif   // EE_AOC

#ifndef EE_AOC   // Art of Conquest: Low-Level Engine/Graphics Engine/GETerrainMesh.cpp
// FUNCTION: EELLE 0x1003cd4d
// Rebuilds the visible terrain for the camera: finds the visible tiles, rebuilds the terrain and water materials,
// adds each tile's polygons with its lowest texture, then with its own, its left, its lower left and its lower
// neighbour's texture blended over it, each with the coordinates of its own texture set (a texture spreads over the
// set's tile coverage), then the water polygons and the map-edge skirts
// DEVIATION (AoC as a mod): opened for override: an expansion blends the terrain's textures its own way (Art of
// Conquest: the best layer at each corner, space tiles)
EE_OVERRIDABLE(presentation)
void GETerrainMesh::UpdateVisibleTerrain(const GETransformation& inCamera, GEViewport& inViewport,
                                         unsigned long inWidth, unsigned long inHeight, unsigned long inScreen,
                                         bool inOrthographic)
{
    this->mVisibleSerial++;   // DEVIATION (speed): not in the original (UpdateFogOfWar)
    std::vector<GE3DPoint> theFrustumPoints;
    GETMMaterial theMaterial;
    GETMQuad theQuad;
    U2DPoint<long> theMinimum;
    U2DPoint<long> theMaximum;
    std::map<GETexture*, unsigned long>::iterator theIterator;
    unsigned long theVertexBase = 0;
    unsigned long i;
    unsigned long theRowCount;
    unsigned long theMaterialIndex;
    long theX;
    long theY;
    long k;
    GETMTilePass thePasses[5];   // DEVIATION: a tile's textures (GetTilePasses)
    unsigned long thePassCount;
    GETMPolygon* thePolygon;
    GETMPolygon* theWaterPolygon;
    unsigned char theWaterInfo;
    memset(this->mTerrainPointVisibility, 0, sizeof(this->mTerrainPointVisibility));
    memset(this->mWaterPointVisibility, 0, sizeof(this->mWaterPointVisibility));
    sHasFrontEdge = false;
    sHasBackEdge = false;
    sHasLeftEdge = false;
    sHasRightEdge = false;
    this->mVisiblePolyCount = 0;
    this->mNumVisibleTiles = 0;
    this->mVisibleTileRows.clear();
    inViewport.GetFrustrumWorldPoints(theFrustumPoints, inOrthographic);
    this->GetTileRowsInVolume(theFrustumPoints, this->mVisibleTileRows, theMinimum, theMaximum);
    // port: the visible tiles stay inside the point arrays (a tile uses its far corner's point too). DEVIATION: with
    // a renderer that keeps the terrain (GetPolygonsWanted false) the rows stay whole, so that the units and trees in
    // all of the view are drawn (EERenderObject::FillRenderLists walks them), and only the points in the arrays' span
    // are made (below)
    const long theSpan = GETM_VISIBLE_POINTS - 3;
    if (this->mPolygonsWanted && (theMaximum.mX - theMinimum.mX > theSpan || theMaximum.mY - theMinimum.mY > theSpan)) {
        std::vector<std::pair<long, std::pair<long, long> > > theKept;
        for (size_t r = 0; r < this->mVisibleTileRows.size(); r++) {
            std::pair<long, std::pair<long, long> > theRow = this->mVisibleTileRows[r];
            if (theRow.first - theMinimum.mY > theSpan || theRow.second.first - theMinimum.mX > theSpan)
                continue;
            if (theRow.second.second - theMinimum.mX > theSpan)
                theRow.second.second = theMinimum.mX + theSpan;
            theKept.push_back(theRow);
        }
        this->mVisibleTileRows.swap(theKept);
    }
    if (theMaximum.mX - theMinimum.mX > theSpan)
        theMaximum.mX = theMinimum.mX + theSpan;
    if (theMaximum.mY - theMinimum.mY > theSpan)
        theMaximum.mY = theMinimum.mY + theSpan;
    this->mVisibleBottomLeftX = theMinimum.mX;
    this->mVisibleBottomLeftY = theMinimum.mY;
    this->mVisibleTileWidth = theMaximum.mX - theMinimum.mX;
    this->mVisibleTileHeight = theMaximum.mY - theMinimum.mY;
    for (theIterator = this->mTerrainMaterialMap.begin(); theIterator != this->mTerrainMaterialMap.end(); theIterator++) {
        if (theIterator->first != NULL)
            theIterator->first->Dereference();
    }
    this->mTerrainMaterialMap.clear();
    this->mTerrainMaterialList.clear();
    for (i = 0; i < this->mWaterAnimationMaterialList.size(); i++) {
        this->mWaterAnimationMaterialList[i].mPolygons.clear();
        this->mWaterAnimationMaterialList[i].mStripIndices.clear();
        this->mWaterAnimationMaterialList[i].mIndices.clear();
    }
    this->mEdgeWorldPoints.clear();
    for (i = 0; (long)i < (long)this->mEdgeRenderVertices.size(); i++)
        delete this->mEdgeRenderVertices[i];
    this->mEdgeRenderVertices.clear();
    this->mTerrainMaterialMap.insert(std::pair<GETexture* const, unsigned long>(NULL, this->mTerrainMaterialList.size()));
    theMaterial.mTexture = NULL;
    this->mTerrainMaterialList.push_back(theMaterial);
    theRowCount = this->mVisibleTileRows.size();
    thePolygon = this->mTerrainPolygons;
    theWaterPolygon = this->mWaterPolygons;
    for (i = 0; i < theRowCount; i++) {
        // port: the visible tiles stay inside the polygon arrays: the rows end before one the arrays have no room for
        // (a tile takes 8 terrain polygons at the most, two for each of its 4 textures, and 2 of water)
        const long theRowTiles = this->mVisibleTileRows[i].second.second - this->mVisibleTileRows[i].second.first + 1;
        // (only while the polygons are made: with a renderer that keeps the terrain none is, GetPolygonsWanted)
        if (this->mPolygonsWanted &&
            (thePolygon - this->mTerrainPolygons + theRowTiles * 8 > GETM_TERRAIN_POLYGONS ||
             theWaterPolygon - this->mWaterPolygons + theRowTiles * 2 > GETM_WATER_POLYGONS)) {
            this->mVisibleTileRows.resize(i);
            break;
        }
        theY = this->mVisibleTileRows[i].first;
        // DEVIATION: the row's tiles in the point arrays' span (all of them while the polygons are made: the rows were
        // cut to it above); the counted tiles are those
        long theRowEnd = this->mVisibleTileRows[i].second.second;
        if (theRowEnd - this->mVisibleBottomLeftX > theSpan)
            theRowEnd = this->mVisibleBottomLeftX + theSpan;
        if (theY - this->mVisibleBottomLeftY > theSpan || this->mVisibleTileRows[i].second.first > theRowEnd)
            continue;
        this->mNumVisibleTiles += theRowEnd - this->mVisibleTileRows[i].second.first + 1;
        for (theX = this->mVisibleTileRows[i].second.first; theX <= theRowEnd; theX++) {
            this->mTerrainPointVisibility[theX - this->mVisibleBottomLeftX][theY - this->mVisibleBottomLeftY] = true;
            this->mTerrainPointVisibility[theX - this->mVisibleBottomLeftX + 1][theY - this->mVisibleBottomLeftY] = true;
            this->mTerrainPointVisibility[theX - this->mVisibleBottomLeftX][theY - this->mVisibleBottomLeftY + 1] = true;
            this->mTerrainPointVisibility[theX - this->mVisibleBottomLeftX + 1][theY - this->mVisibleBottomLeftY + 1] = true;
            theQuad.mVertices[0] =
                &this->mTerrainRenderVertices[theX - this->mVisibleBottomLeftX + 1][theY - this->mVisibleBottomLeftY + 1];
            theQuad.mVertices[1] = &this->mTerrainRenderVertices[theX - this->mVisibleBottomLeftX][theY - this->mVisibleBottomLeftY + 1];
            theQuad.mVertices[2] = &this->mTerrainRenderVertices[theX - this->mVisibleBottomLeftX][theY - this->mVisibleBottomLeftY];
            theQuad.mVertices[3] = &this->mTerrainRenderVertices[theX - this->mVisibleBottomLeftX + 1][theY - this->mVisibleBottomLeftY];
            // DEVIATION: the tile's textures from GetTilePasses (the original's rule, moved there so that a terrain
            // kept on the GPU builds its tiles with it too)
            thePassCount = this->mPolygonsWanted ? this->GetTilePasses(theX, theY, thePasses) : 0;
            for (k = 0; k < (long)thePassCount; k++) {
                GETexture* theTexture = thePasses[k].mTexture;
                theIterator = this->mTerrainMaterialMap.find(theTexture);
                if (theIterator == this->mTerrainMaterialMap.end()) {
                    theMaterialIndex = this->mTerrainMaterialList.size();
                    this->mTerrainMaterialMap.insert(
                        std::pair<GETexture* const, unsigned long>(theTexture, this->mTerrainMaterialList.size()));
                    theMaterial.mTexture = theTexture;
                    this->mTerrainMaterialList.push_back(theMaterial);
                    theTexture->Reference();
                } else
                    theMaterialIndex = theIterator->second;
                for (int theCorner = 0; theCorner < 4; theCorner++) {
                    theQuad.mUV[theCorner] = thePasses[k].mUV[theCorner];
                    theQuad.mAlpha[theCorner] = thePasses[k].mAlpha[theCorner];
                }
                this->AddTilePolys(theX, theY, theQuad, thePolygon, theMaterialIndex);
            }
            TrackVisibleEdges(*this, theX, theY);
            if (!this->GetIsWaterTile(theX, theY))
                continue;
            theQuad.mVertices[2] = &this->mWaterRenderVertices[theX - this->mVisibleBottomLeftX][theY - this->mVisibleBottomLeftY];
            theQuad.mVertices[1] =
                &this->mWaterRenderVertices[theX - this->mVisibleBottomLeftX][theY - this->mVisibleBottomLeftY + 1];
            theQuad.mVertices[0] =
                &this->mWaterRenderVertices[theX - this->mVisibleBottomLeftX + 1][theY - this->mVisibleBottomLeftY + 1];
            theQuad.mVertices[3] =
                &this->mWaterRenderVertices[theX - this->mVisibleBottomLeftX + 1][theY - this->mVisibleBottomLeftY];
            this->mWaterPointVisibility[theX - this->mVisibleBottomLeftX][theY - this->mVisibleBottomLeftY] = true;
            this->mWaterPointVisibility[theX - this->mVisibleBottomLeftX + 1][theY - this->mVisibleBottomLeftY] = true;
            this->mWaterPointVisibility[theX - this->mVisibleBottomLeftX][theY - this->mVisibleBottomLeftY + 1] = true;
            this->mWaterPointVisibility[theX - this->mVisibleBottomLeftX + 1][theY - this->mVisibleBottomLeftY + 1] = true;
            theQuad.mUV[2] = GETextureCoordinate(0.0f, 1.0f);
            theQuad.mUV[1] = GETextureCoordinate(0.0f, 0.0f);
            theQuad.mUV[3] = GETextureCoordinate(1.0f, 1.0f);
            theQuad.mUV[0] = GETextureCoordinate(1.0f, 0.0f);
            theWaterInfo = this->GetTile(theX, theY)->mWaterInfo;
            theQuad.mAlpha[2] = (theWaterInfo & 2) ? 0.0f : 0.5f;
            theQuad.mAlpha[1] = (theWaterInfo & 4) ? 0.0f : 0.5f;
            theQuad.mAlpha[0] = (theWaterInfo & 8) ? 0.0f : 0.5f;
            theQuad.mAlpha[3] = (theWaterInfo & 16) ? 0.0f : 0.5f;
            if (this->mPolygonsWanted)   // DEVIATION: not while a renderer keeps the terrain (GetPolygonsWanted)
                this->AddWaterPolys(theX, theY, theQuad, theWaterPolygon,
                                    this->mWaterTextureIndices[theX % 33][theY % 33]);
        }
    }
    if (!this->mPolygonsWanted)   // DEVIATION: no skirts while a renderer keeps the terrain (GetPolygonsWanted)
        sHasFrontEdge = sHasBackEdge = sHasLeftEdge = sHasRightEdge = false;
    if (sHasFrontEdge)
        this->GenerateFrontEdgePolygons(inViewport, sFrontEdge, thePolygon, theVertexBase);
    if (sHasBackEdge)
        this->GenerateBackEdgePolygons(inViewport, sBackEdge, thePolygon, theVertexBase);
    if (sHasLeftEdge)
        this->GenerateLeftEdgePolygons(inViewport, sLeftEdge, thePolygon, theVertexBase);
    if (sHasRightEdge)
        this->GenerateRightEdgePolygons(inViewport, sRightEdge, thePolygon, theVertexBase);
    this->GenerateCornerFrontLeftPolygons(inViewport, sFrontEdge, sHasFrontEdge, sLeftEdge, sHasLeftEdge, thePolygon,
                                    theVertexBase);
    this->GenerateCornerFrontRightPolygons(inViewport, sFrontEdge, sHasFrontEdge, sRightEdge, sHasRightEdge,
                                     thePolygon, theVertexBase);
    this->GenerateCornerBackLeftPolygons(inViewport, sBackEdge, sHasBackEdge, sLeftEdge, sHasLeftEdge, thePolygon,
                                   theVertexBase);
    this->GenerateCornerBackRightPolygons(inViewport, sBackEdge, sHasBackEdge, sRightEdge, sHasRightEdge, thePolygon,
                                    theVertexBase);
    for (i = 0; i < this->mTerrainMaterialList.size(); i++) {
        this->mTerrainMaterialList[i].mStripIndices.resize(this->mTerrainMaterialList[i].mPolygons.size() + 2);
        this->mTerrainMaterialList[i].mIndices.resize(this->mTerrainMaterialList[i].mPolygons.size() + 2);
    }
    for (i = 0; i < this->mWaterAnimationMaterialList.size(); i++) {
        this->mWaterAnimationMaterialList[i].mStripIndices.resize(this->mWaterAnimationMaterialList[i].mPolygons.size() + 2);
        this->mWaterAnimationMaterialList[i].mIndices.resize(this->mWaterAnimationMaterialList[i].mPolygons.size() + 2);
    }
}
#endif   // EE_AOC


// FUNCTION: LLE 0x1002d2a6
// Marks or clears a tile as space, updating the space-tile count and the shorelines of it and its eight neighbours
// DEVIATION (AoC as a mod): Art of Conquest's member, in both games
void GETerrainMesh::SetIsSpace(unsigned long inX, unsigned long inY, bool inIsSpace)
{
    this->NoteChanged(inX, inY);   // DEVIATION: the change journal (TakeChanges)
    GETMTile* theTile = this->GetTile(inX, inY);
    unsigned long theX;
    unsigned long theY;
    if (inIsSpace) {
        if ((theTile->mWaterInfo & kWaterInfoSpace) == 0) {
            theTile->mWaterInfo |= kWaterInfoSpace;
            this->mSpaceTileCount++;
            for (theY = inY - 1; theY <= inY + 1; theY++) {
                for (theX = inX - 1; theX <= inX + 1; theX++) {
                    if (this->GetIsValidTile(theX, theY))
                        this->ComputeShorelines(theX, theY);
                }
            }
        }
    } else if ((theTile->mWaterInfo & kWaterInfoSpace) != 0) {
        theTile->mWaterInfo &= kWaterInfoWaterMask;
        for (theY = inY - 1; theY <= inY + 1; theY++) {
            for (theX = inX - 1; theX <= inX + 1; theX++) {
                if (this->GetIsValidTile(theX, theY))
                    this->ComputeShorelines(theX, theY);
            }
        }
        this->mSpaceTileCount--;
    }
}

// FUNCTION: LLE 0x1002c264
// Returns whether a tile is a space tile; false off the map
// DEVIATION (AoC as a mod): Art of Conquest's member, in both games
bool GETerrainMesh::GetIsSpaceTile(unsigned long inX, unsigned long inY) const
{
    if (!this->GetIsValidTile(inX, inY))
        return false;
    return (this->mTileRows[inY].mTiles[inX - this->mTileRows[inY].mStart].mWaterInfo & kWaterInfoSpace) != 0;
}

// Returns the cliff vertices the rasterizer fills in
// (0x100125c2; an inline member)
// DEVIATION (AoC as a mod): Art of Conquest's member, in both games
std::vector<GETerrainMesh::GETMRenderVertex*>& GETerrainMesh::GetCliffRenderVertices()
{
    return this->mCliffRenderVertices;
}

// Returns the cliff vertices' world points
// (0x100125c9; an inline member)
// DEVIATION (AoC as a mod): Art of Conquest's member, in both games
std::vector<GE3DPoint>& GETerrainMesh::GetCliffWorldPoints()
{
    return this->mCliffWorldPoints;
}

// FUNCTION: LLE 0x1002d3c1
// Loads the map size, each tile's texture set (unknown ids become 0) and water info, each point's height and colour,
// and the fractal seed, then recomputes every normal; returns the first read error
// DEVIATION (AoC as a mod): Art of Conquest's text, in both games (Empire Earth's Low-Level Engine.dll 0x1003f4dd)
long GETerrainMesh::Load(unsigned long inMajorVersion, unsigned long inMinorVersion, FSFile& inFile)
{
    this->NoteChangedAll();   // DEVIATION: the change journal (TakeChanges)
    long theResult;
    unsigned long i;
    unsigned long j;
    unsigned long k;
    unsigned char theTextureSetID;
    float theZ;
    theResult = inFile.Read(this->mPlayableWidth);
    if (theResult == 0) {
        theResult = inFile.Read(this->mPlayableHeight);
        if (theResult == 0) {
            this->CreateFlatMesh(this->mPlayableWidth, this->mPlayableHeight);
            // Stop at the first failed read and report it (later reads used to go on and hide the error).
            for (j = 0; j < this->mTileRowCount && theResult == 0; j++) {
                for (i = 0; i < this->mTileRows[j].mCount; i++) {
                    theResult = inFile.Read(theTextureSetID);
                    if (theResult != 0)
                        break;
                    if (theTextureSetID < this->mRegisteredTextureSets.size() &&
                        this->mRegisteredTextureSets[theTextureSetID] != NULL)
                        this->mTileRows[j].mTiles[i].mTextureSetID = theTextureSetID;
                    else
                        this->mTileRows[j].mTiles[i].mTextureSetID = 0;
                    theResult = inFile.Read(this->mTileRows[j].mTiles[i].mWaterInfo);
                    if (theResult != 0)
                        break;
                    // DEVIATION (AoC as a mod): the space tiles counted from their bit (mSpaceTileCount)
                    if ((this->mTileRows[j].mTiles[i].mWaterInfo & kWaterInfoSpace) != 0)
                        this->mSpaceTileCount++;
                }
            }
            for (j = 0; j < this->mPointRowCount && theResult == 0; j++) {
                for (k = 0; k < this->mPointRows[j].mCount; k++) {
                    theResult = inFile.Read(theZ);
                    if (theResult != 0)
                        break;
                    this->mPointRows[j].mPoints[k].mZ = theZ;
                    this->mMinimumZ = min(this->mMinimumZ, theZ);
                    this->mMaximumZ = max(this->mMaximumZ, theZ);
                    theResult = inFile.Read(this->mPointRows[j].mPoints[k].mColorTableIndex);
                    if (theResult != 0)
                        break;
                }
            }
            if (theResult == 0) {
                theResult = inFile.Read(this->mFractalSeed);
                this->mFractal->ComputeFractal(0.0f, 10.5f, this->mFractalSeed);
            }
            for (j = 0; j < this->mPointRowCount; j++) {
                for (i = 0; i < this->mPointRows[j].mCount; i++)
                    this->ComputeVertexNormal(this->mPointRows[j].mStart + i, j);
            }
        }
    }
    return theResult;
}

// FUNCTION: LLE 0x1002d656
// Writes the map size, each tile's texture set and water info, each point's height and colour, and the fractal seed;
// returns the first write error
long GETerrainMesh::Save(FSFile& inFile) const
{
    long theResult;
    unsigned long i;
    unsigned long j;
    unsigned long k;
    theResult = inFile.Write(this->mPlayableWidth);
    if (theResult != 0 || (theResult = inFile.Write(this->mPlayableHeight)) != 0)
        return theResult;
    for (j = 0; j < this->mTileRowCount; j++) {
        for (i = 0; i < this->mTileRows[j].mCount; i++) {
            if ((theResult = inFile.Write(this->mTileRows[j].mTiles[i].mTextureSetID)) != 0 ||
                (theResult = inFile.Write(this->mTileRows[j].mTiles[i].mWaterInfo)) != 0)
                break;
        }
        if (theResult != 0)
            break;
    }
    // A failed tile write ends the save (the point writes used to replace its error).
    for (j = 0; j < this->mPointRowCount && theResult == 0; j++) {
        for (k = 0; k < this->mPointRows[j].mCount; k++) {
            if ((theResult = inFile.Write(this->mPointRows[j].mPoints[k].mZ)) != 0)
                break;
            if ((theResult = inFile.Write(this->mPointRows[j].mPoints[k].mColorTableIndex)) != 0)
                break;
        }
        if (theResult != 0)
            break;
    }
    if (theResult == 0)
        theResult = inFile.Write(this->mFractalSeed);
    return theResult;
}
