// C:\EEX\Low-Level Engine\User Interface\UIBFull.cpp
// Unit flags (calibrated, docs/CALIBRATION.md "lle"): -O1 -G6 -MD -GR -DLOWLEVELENGINE_EXPORTS
//
// 0x1005c84e..0x1005d3a1: first includer of UITextureBackground.h (UIBFull.cpp sorts before UITextureBackground.cpp
// and UIBitmapBackground.cpp), so it emits UITextureBackground's inline members first (0x1005c84e..0x1005c9f9), then
// UIBFull's (GetBackgroundBitmap, the copy ctor, ??_E; operator= is ICF-folded at 0x10078dda), the U2D key init
// chains, the ctor and the out-of-line members. UIBitmap.cpp starts at 0x1005d3a1.
#include <windows.h>

#include "lle/LowLevelEngine.h"
#include "lle/GEColor.h"
#include "lle/GESurface.h"
#include "lle/GETextureCoordinate.h"
#include "lle/GETextureManager.h"
#include "lle/GETexture.h"
#include "GEWindow.h"
#include "lle/GEScreen.h"
#include "lle/GEViewport.h"
#include "lle/GEVertexArray.h"
#include "lle/U2DRectangle.h"
#include "lle/GERasterizer.h"
#include "lle/GEBitmap.h"
#include "lle/FSFileSpec.h"
#include "lle/FSArchive.h"
#include "lle/FSPath.h"
#include "lle/TSCriticalSection.h"
#include "lle/UIForm.h"
#include "lle/UIManager.h"
#include "lle/UIBFull.h"
#include "lle/UIAnchor.h"   // DEVIATION: the widescreen layout

// DEVIATION: not in the original, whose full-screen backgrounds are always a grid of tiles. A picture in place of
// that grid is one whole file, <file>.png, at least as wide and as tall as the background's texture rectangle (the
// main menu's mainmenuback.png). A smaller <file>.png beside the tiles is another picture under the same name:
// textures\Splash is the loading screen's tiles and also the ripple splash.png (128 by 128), which stretched out
// black. With no tiles, the png is the picture whatever its size. Asked once, by the constructor (mIsOnePicture).
static unsigned long EEBigEndian32(const unsigned char* inBytes)
{
    return ((unsigned long)inBytes[0] << 24) | ((unsigned long)inBytes[1] << 16) |
           ((unsigned long)inBytes[2] << 8) | inBytes[3];
}

// The png's own width and height, from its IHDR, cover the rectangle the grid was drawn into
static bool EEPngCovers(FSFileSpec* inFile, const GERectangle& inTextureRectangle)
{
    unsigned char theHeader[24];
    unsigned long theRead = 0;
    if (inFile->Open(kFileAccessRead) != kErrorOK)
        return false;
    long theResult = inFile->Read(theHeader, sizeof(theHeader), theRead);
    inFile->Close();
    if (theResult != kErrorOK || theRead < sizeof(theHeader))
        return false;
    if (theHeader[0] != 0x89 || theHeader[1] != 'P' || theHeader[2] != 'N' || theHeader[3] != 'G' ||
        theHeader[4] != '\r' || theHeader[5] != '\n' || theHeader[6] != 0x1a || theHeader[7] != '\n' ||
        theHeader[12] != 'I' || theHeader[13] != 'H' || theHeader[14] != 'D' || theHeader[15] != 'R')
        return false;
    float theWidth = (float)EEBigEndian32(theHeader + 16);
    float theHeight = (float)EEBigEndian32(theHeader + 20);
    return theWidth >= inTextureRectangle.GetWidth() && theHeight >= inTextureRectangle.GetHeight();
}

static bool EEFindAndDrop(FSPath* inPath, const UString& inName)
{
    FSFileSpec* theFile = NULL;
    if (inPath->FindFile(inName, theFile) != kErrorOK)
        return false;
    delete theFile;
    return true;
}

static bool EEIsOnePicture(UIForm* inForm, const UString& inTextureFileName, const GERectangle& inTextureRectangle)
{
    if (!(inTextureFileName.GetLength() > 0) || strrchr(inTextureFileName, '.'))
        return false;
    unsigned long theScreen = inForm->GetManager()->GetScreen();
    FSPath* thePath = inForm->GetManager()->GetRasterizer()->GetTextureManager(theScreen)->GetTexturePath();
    FSFileSpec* theFile = NULL;
    if (thePath->FindFile(inTextureFileName + ".png", theFile) != kErrorOK)
        return false;
    // LoadBackground's first tile is <file>_1_1; a png is tried before a tga, and an sst is the other cache name
    bool theTiles = EEFindAndDrop(thePath, inTextureFileName + "_1_1.png") ||
                    EEFindAndDrop(thePath, inTextureFileName + "_1_1.tga") ||
                    EEFindAndDrop(thePath, inTextureFileName + "_1_1.sst");
    bool theOne = !theTiles || EEPngCovers(theFile, inTextureRectangle);
    delete theFile;
    return theOne;
}

// FUNCTION: LLE 0x1005cbc2
// Creates a full-screen background tiled from a grid of bitmaps (columns x rows)
// DEVIATION: one tile when the picture is there as one whole file (EEIsOnePicture, mIsOnePicture)
UIBFull::UIBFull(unsigned long inBackgroundID, const UString& inTextureFileName,
                 const GETextureDescription& inDescription, const GERectangle& inTextureRectangle,
                 const UILayoutUtility& inLayout, UIForm* inForm, unsigned long inDrawPriority, unsigned long inColumns,
                 unsigned long inRows, bool inVisible)
    : UITextureBackground(inBackgroundID, inTextureFileName, inDescription, inTextureRectangle, inLayout, inForm,
                          inDrawPriority, inVisible)
{
    this->mBitmaps = NULL;
    this->mIsOnePicture = EEIsOnePicture(inForm, inTextureFileName, inTextureRectangle);
    if (this->mIsOnePicture)
        this->SetNumberColumnsAndRows(1, 1);
    else
        this->SetNumberColumnsAndRows(inColumns, inRows);
}

// DEVIATION: not in the original, where LoadBackground sets a tile's texture up in its loop: the same calls, for a
// tile of the grid and for the one whole picture
static void EESetUpBackgroundTexture(GETexture* inTexture)
{
    inTexture->SetStageAlphaMode(kStageOpModulate, -1);
    inTexture->SetStageColorMode(kStageOpModulate, -1);
    inTexture->SetStageMinFilterMode(1, -1);
    inTexture->SetStageMagFilterMode(1, -1);
    inTexture->SetStageMipFilterMode(kMipFilterPoint, -1);
    inTexture->SetStageMipMapBias(-0.75f, -1);
    inTexture->SetStageTextureAddressingMode(kAddressingClamp, -1);
}

// FUNCTION: LLE 0x1005cc03
// Destroys the background, releasing every tile bitmap
UIBFull::~UIBFull()
{
    unsigned long theRow;
    unsigned long theColumn;
    for (theRow = 0; theRow < this->mRows; theRow++)
        for (theColumn = 0; theColumn < this->mColumns; theColumn++)
            this->GetBackgroundBitmap(theColumn, theRow)->Dereference();
    delete[] this->mBitmaps;
}

// FUNCTION: LLE 0x1005cc64
// Draws the tiles that overlap the given rectangle, each stretched to its share of the form and clipped
long UIBFull::DrawBackground(const GERectangle& inRectangle)
{
    GERectangle theClipped;
    long theResult = kErrorOK;
    GERectangle theDrawRectangle;
    GERectangle theTileRectangle;
    GERectangle theTextureRectangle;
    unsigned long theScreen;
    float theTileWidth;
    float theTileHeight;
    float theLeft;
    float theTop;
    unsigned long theFirstRow;
    unsigned long theLastRow;
    unsigned long theFirstColumn;
    unsigned long theLastColumn;
    unsigned long theRow;
    unsigned long theColumn;
    // DEVIATION: a background the widescreen layout holds with its form's composition (UIAnchor::GetIsHeldBackground)
    // is drawn in its own rectangle; every other is drawn over its form's, as the original draws them all
    const GERectangle& theArea = UIAnchor::GetIsHeldBackground(this->mForm->GetFormID(), this->GetBackgroundID())
                                     ? this->mRectangle
                                     : this->mForm->GetRectangle();
    theDrawRectangle = theArea;
    theDrawRectangle.And(inRectangle);
    theScreen = this->mForm->GetManager()->GetScreen();
    GEScreen* theScreenObject = this->mForm->GetManager()->GetRasterizer()->GetScreen(theScreen);
    float theTextureWidth = (float)this->mBitmaps[0]->GetTexture(theScreen)->GetWidth();
    float theTextureHeight = (float)this->mBitmaps[0]->GetTexture(theScreen)->GetHeight();
    theTextureRectangle = GERectangle(0.0f, 0.0f, theTextureWidth, theTextureHeight);
    theTileWidth = (theArea.GetWidth() + 1.0f) / this->mTextureRectangle.GetWidth() * theTextureWidth;
    theTileHeight = (theArea.GetHeight() + 1.0f) / this->mTextureRectangle.GetHeight() * theTextureHeight;
    theLeft = theArea.GetLeft();
    theTop = theArea.GetTop();
    theFirstRow = UMFloor((theDrawRectangle.GetTop() - theTop) / theTileHeight);
    theLastRow = UMFloor((theDrawRectangle.GetBottom() - theTop) / theTileHeight);
    theFirstColumn = UMFloor((theDrawRectangle.GetLeft() - theLeft) / theTileWidth);
    theLastColumn = UMFloor((theDrawRectangle.GetRight() - theLeft) / theTileWidth);
    if (theLastRow >= this->mRows)
        theLastRow = this->mRows - 1;
    if (theLastColumn >= this->mColumns)
        theLastColumn = this->mColumns - 1;
    for (theRow = theFirstRow; theRow <= theLastRow; theRow++) {
        for (theColumn = theFirstColumn; theColumn <= theLastColumn; theColumn++) {
            unsigned long theIndex = this->mColumns * theRow + theColumn;
            theTileRectangle = GERectangle(GE2DPoint(theColumn * theTileWidth + theLeft, theRow * theTileHeight + theTop),
                                           theTileWidth, theTileHeight);
            if (!theDrawRectangle.And(theTileRectangle, theClipped))
                continue;
            this->mBitmaps[theIndex]->ComputeStretchedCoordsAndScale(theTileRectangle, theClipped, theTextureRectangle,
                                                               theScreen);
            this->mBitmaps[theIndex]->SetLocation(theClipped.GetTopLeft());
            this->mBitmaps[theIndex]->SetOpacity(this->mForm->GetFadeOpacity());
            theResult = this->mForm->GetManager()->GetRasterizer()->Draw(this->mBitmaps[theIndex], theScreen);
        }
    }
    return theResult;
}

// FUNCTION: LLE 0x1005cfe0
// Loads one texture per tile, named <file>_<row>_<column> (1-based), and assigns it to the tile bitmap
// DEVIATION (AoC as a mod): Art of Conquest's text, in both games (Empire Earth's Low-Level Engine.dll 0x1006433c): a
// dotted name keeps its extension last; no background of Empire Earth's table has a dot in its file name
// DEVIATION: a picture that is there as one whole file (mIsOnePicture) is loaded under its own name as the one tile,
// and the texture rectangle, by which DrawBackground sizes a tile, becomes that picture's own size. A tile's texture
// is set up by EESetUpBackgroundTexture (the calls that stood here)
long UIBFull::LoadBackground()
{
    GETextureDescription theDescription = this->mTextureDescription;
    UString theColumnString;
    UString theRowString;
    UString theFileName;
    unsigned long theScreen = this->mForm->GetManager()->GetScreen();
    GETextureManager* theManager = this->mForm->GetManager()->GetRasterizer()->GetTextureManager(theScreen);
    if (this->mIsOnePicture && this->mColumns == 1 && this->mRows == 1) {
        GETexture* theTexture = theManager->LoadTexture(this->mTextureFileName, theDescription);
        EESetUpBackgroundTexture(theTexture);
        this->mBitmaps[0]->SetTexture(theTexture, theScreen);
        this->mTextureRectangle = GERectangle(0.0f, 0.0f, (float)theTexture->GetWidth(), (float)theTexture->GetHeight());
        return kErrorOK;
    }
    for (unsigned long theRow = 0; theRow < this->mRows; theRow++) {
        char theNumber[4];
        PlatIToA(theRow + 1, theNumber, 10);
        theRowString = theNumber;
        for (unsigned long theColumn = 0; theColumn < this->mColumns; theColumn++) {
            unsigned long theIndex = this->mColumns * theRow + theColumn;
            PlatIToA(theColumn + 1, theNumber, 10);
            theColumnString = theNumber;
            const char* theExtension = strrchr(this->mTextureFileName, '.');
            if (theExtension) {
                char theBuffer[256];
                memcpy(theBuffer, (const char*)this->mTextureFileName, theExtension - (const char*)this->mTextureFileName);
                sprintf(theBuffer + (theExtension - (const char*)this->mTextureFileName), "_%ld_%ld%s", theRow + 1,
                        theColumn + 1, theExtension);
                theFileName = theBuffer;
            } else
                theFileName = this->mTextureFileName + "_" + theRowString + "_" + theColumnString;
            GETexture* theTexture = theManager->LoadTexture(theFileName, theDescription);
            EESetUpBackgroundTexture(theTexture);
            this->mBitmaps[theIndex]->SetTexture(theTexture, theScreen);
        }
    }
    return kErrorOK;
}

// FUNCTION: LLE 0x1005d227
// Replaces one tile's texture under the form's background lock
void UIBFull::SetBitmapTexture(GETexture* inTexture, unsigned long inColumn, unsigned long inRow)
{
    this->mForm->LockDrawBackground();
    this->GetBackgroundBitmap(inColumn, inRow)->SetTexture(inTexture, this->mForm->GetManager()->GetScreen());
    this->mForm->UnlockDrawBackground();
}

// FUNCTION: LLE 0x1005d274
// Resizes the tile grid, releasing the old tile bitmaps and creating empty new ones
void UIBFull::SetNumberColumnsAndRows(unsigned long inColumns, unsigned long inRows)
{
    if (this->mBitmaps) {
        for (unsigned long theRow = 0; theRow < this->mRows; theRow++)
            for (unsigned long theColumn = 0; theColumn < this->mColumns; theColumn++)
                this->GetBackgroundBitmap(theColumn, theRow)->Dereference();
        delete[] this->mBitmaps;
    }
    this->mColumns = inColumns;
    this->mRows = inRows;
    this->mBitmaps = new GEBitmap*[inColumns * inRows];
    for (unsigned long theRow = 0; theRow < this->mRows; theRow++)
        for (unsigned long theColumn = 0; theColumn < this->mColumns; theColumn++) {
            unsigned long theIndex = this->mColumns * theRow + theColumn;
            this->mBitmaps[theIndex] = new GEBitmap;
        }
}

// FUNCTION: LLE 0x1005d335
// Detaches every tile's texture; always kErrorOK
long UIBFull::UnloadBackground()
{
    unsigned long theRow;
    unsigned long theColumn;
    unsigned long theScreen = this->mForm->GetManager()->GetScreen();
    for (theRow = 0; theRow < this->mRows; theRow++)
        for (theColumn = 0; theColumn < this->mColumns; theColumn++) {
            GEBitmap* theBitmap = this->GetBackgroundBitmap(theColumn, theRow);
            if (theBitmap && theBitmap->GetTexture(theScreen))
                theBitmap->SetTexture(NULL, theScreen);
        }
    return kErrorOK;
}

// Header-inline members first emitted here (UITextureBackground.h, then UIBFull.h; names in analysis/lle/names.txt)
// SYNTHETIC: LLE 0x1005c84e
// SYNTHETIC: LLE 0x1005c899
// SYNTHETIC: LLE 0x1005c8b3
// SYNTHETIC: LLE 0x1005c8b7
// SYNTHETIC: LLE 0x1005c8bb
// SYNTHETIC: LLE 0x1005c8bf
// SYNTHETIC: LLE 0x1005c8d2
// SYNTHETIC: LLE 0x1005c8f0
// SYNTHETIC: LLE 0x1005c930
// SYNTHETIC: LLE 0x1005c976
// SYNTHETIC: LLE 0x1005c9f9
// SYNTHETIC: LLE 0x1005ca0e
// SYNTHETIC: LLE 0x1005ca41

// Compiler-generated: the U2D key init chains (names in analysis/lle/names.txt)
// SYNTHETIC: LLE 0x1005caa2
// SYNTHETIC: LLE 0x1005caac
// SYNTHETIC: LLE 0x1005cabc
// SYNTHETIC: LLE 0x1005cac8
// SYNTHETIC: LLE 0x1005cad2
// SYNTHETIC: LLE 0x1005cadc
// SYNTHETIC: LLE 0x1005caec
// SYNTHETIC: LLE 0x1005caf8
// SYNTHETIC: LLE 0x1005cb02
// SYNTHETIC: LLE 0x1005cb0c
// SYNTHETIC: LLE 0x1005cb1c
// SYNTHETIC: LLE 0x1005cb28
// SYNTHETIC: LLE 0x1005cb32
// SYNTHETIC: LLE 0x1005cb3c
// SYNTHETIC: LLE 0x1005cb4c
// SYNTHETIC: LLE 0x1005cb58
// SYNTHETIC: LLE 0x1005cb62
// SYNTHETIC: LLE 0x1005cb6c
// SYNTHETIC: LLE 0x1005cb7c
// SYNTHETIC: LLE 0x1005cb88
// SYNTHETIC: LLE 0x1005cb92
// SYNTHETIC: LLE 0x1005cb9c
// SYNTHETIC: LLE 0x1005cbac
// SYNTHETIC: LLE 0x1005cbb8
