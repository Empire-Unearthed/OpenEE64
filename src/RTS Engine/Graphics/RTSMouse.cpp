// C:\EEX\RTS Engine\Graphics\RTSMouse.cpp (__FILE__ 0x4beb70). The mouse (RTTI RTSMouse, vtable 0x441c74):
// 0x11ab55..0x11b54e (the transparency colour's init chain, the ctor .. Update; RTSMousePointer.cpp opens the next
// unit at 0x11b54e). Unit flags: the exe's module set.
#include <windows.h>
#include <string.h>

#include <atomic>
#include <map>
#include <vector>

#include "lle/LowLevelEngine.h"
#include "platform/PlatWindow.h"
#include "lle/Graphics Engine.h"   // DEVIATION: GEUnpackRed.. (RTSGetPointerPixels)
#include "lle/GEColor.h"
#include "lle/GESurface.h"
#include "lle/GETextureManager.h"
#include "GEWindow.h"
#include "lle/GEScreen.h"
#include "lle/FSArchive.h"
#include "lle/FSPath.h"
#include "lle/FSFileSpec.h"
#include "lle/TSCriticalSection.h"
#include "lle/TSScheduler.h"
#include "lle/Input System.h"
#include "lle/ISMouse.h"
#include "lle/ISEntity.h"

#include <memory>
#include <mutex>
#include "gx/GX.h"   // DEVIATION: GXSetPointerOverlay
#include "ee/EEMouse.h"
#include "lle/GERenderState.h"
// 0x4be9f8: the pointer textures, by pointer index (Virtual0C); the last slot repeats the blank pointer
static const char* sPointerFiles[10] = {
    "Textures\\Normal Pointer.tga",
    "Textures\\Attack Pointer.tga",
    "Textures\\Invalid Target Pointer.tga",
    "Textures\\Target Too Close Pointer.tga",
    "Textures\\Gather Pointer.tga",
    "Textures\\Build Pointer.tga",
    "Textures\\Blank Pointer.tga",
    "Textures\\No LOS.tga",
    "Textures\\Plus Pointer.tga",
    "Textures\\Blank Pointer.tga",
};
// 0x5297a8: the pointer textures' transparent colour (blue)
static GEColor sTransparencyColor(0.0f, 0.0f, 1.0f);

extern GEWindow* gGameWindow;   // the screen the game draws (Empire Earth.cpp)

// DEVIATION: not in the original, which draws the pointer's 32 x 32 art pixel for pixel, so that it is a smaller
// part of a larger screen. The pointer is drawn at a scale (gMouseScale, ee/EEMouse.h): the settings' percent of the
// art, or fitted to the window's height, where a window 768 high has the art's own size. The scale of the frame is
// taken once (BeginFrame): what is saved under the pointer and what is drawn over it have one size. The save-under
// surfaces are kSaveUnderSize a side for it (were 32), and the scale ends where the pointer fills them
unsigned long gMouseScale;
static const long kSaveUnderSize = 192;
static float sDrawnScale = 1.0f;

float RTSGetPointerScale(float inHeight)
{
    float theScale = gMouseScale != 0 ? gMouseScale * 0.01f : inHeight / 768.0f;
    if (theScale < 0.25f)
        theScale = 0.25f;
    if (theScale > kSaveUnderSize / 32.0f)
        theScale = kSaveUnderSize / 32.0f;
    return theScale;
}

static float GetPointerScale()
{
    return RTSGetPointerScale(gGameWindow != NULL ? (float)gGameWindow->GetHeight() : 768.0f);
}

// DEVIATION: not in the original. The pointer is the system's own, with the game's picture (UpdateSystemPointer):
// the original drew it into every frame (and in the menus from its own thread, every 25 ms), so the pointer on the
// screen trailed the mouse by the frames waiting to be shown, where the system's pointer moves as the mouse does. The
// game draws its own only while the system's cannot stand for it: while the pointer is held (the camera's free look
// and the grab scroll freeze the game's pointer while the mouse moves), while the mouse is suspended (the lobby has
// the pointer), and for a picture no system pointer could be made of.
static std::atomic<bool> sOnSystemPointer(false);
// DEVIATION: not in the original. The game's own pointer over the frames (RTSMouseDrawOwnPointer): the picture of
// each system pointer as it was made (the very pixels), the one now shown (the interface's thread sets it, the
// graphics thread takes it), and whether the system's pointer is hidden for it yet
struct RTSPointerPicture {
    std::vector<uint32_t> mPixels;
    int mWidth, mHeight;
};
static std::map<unsigned long, std::shared_ptr<RTSPointerPicture> > sSystemPictures;   // by RTSSystemPointerKey
static std::mutex sShownPictureLock;
static std::shared_ptr<RTSPointerPicture> sShownPicture;
static std::atomic<bool> sOwnPointer(false);
static std::atomic<bool> sSystemPointerHidden(false);
// the frames that have gone to the window with the game's own pointer before the system's is hidden: the first of
// them is on the screen by then, so there is no moment with neither
static const unsigned long kOwnPointerShown = 2;
static std::map<unsigned long, void*> sSystemPointers;     // by RTSSystemPointerKey; NULL: none could be made
static float sSystemPointerScale = 0.0f;                    // the scale they were made at
static std::atomic<unsigned long> sPointerGeneration(0);    // Load counts: new pictures
static unsigned long sSystemPointerGeneration = 0;          // the pictures they were made of

static unsigned long RTSSystemPointerKey(unsigned long inPointer, bool inShiftMode)
{
    return inPointer * 2 + (inShiftMode ? 1 : 0);
}

bool RTSGetPointerPixels(GESurface* inSurface, std::vector<uint32_t>& outPixels, int& outWidth, int& outHeight)
{
    if (inSurface == NULL || inSurface->Lock() != kErrorOK)
        return false;
    outWidth = (int)inSurface->GetWidth();
    outHeight = (int)inSurface->GetHeight();
    unsigned long theFormat = inSurface->GetPixelFormat();
    unsigned long theBytes = (inSurface->GetPixelDepth() + 7) / 8;
    const GEColor& theKey = inSurface->GetTransparencyColor();
    unsigned char theKeyRed = (unsigned char)(theKey.GetRed() * 255.0f + 0.5f);
    unsigned char theKeyGreen = (unsigned char)(theKey.GetGreen() * 255.0f + 0.5f);
    unsigned char theKeyBlue = (unsigned char)(theKey.GetBlue() * 255.0f + 0.5f);
    outPixels.assign((size_t)outWidth * outHeight, 0);
    for (int y = 0; y < outHeight; y++) {
        const unsigned char* theRow = inSurface->GetMemoryAddress() + (size_t)y * inSurface->GetBytesPerRow();
        for (int x = 0; x < outWidth; x++) {
            unsigned long theColor = 0;
            memcpy(&theColor, theRow + x * theBytes, theBytes < sizeof(theColor) ? theBytes : sizeof(theColor));
            unsigned char theRed = GEUnpackRed(theFormat, theColor);
            unsigned char theGreen = GEUnpackGreen(theFormat, theColor);
            unsigned char theBlue = GEUnpackBlue(theFormat, theColor);
            if (theRed != theKeyRed || theGreen != theKeyGreen || theBlue != theKeyBlue)
                outPixels[(size_t)y * outWidth + x] = 0xff000000u | (theRed << 16) | (theGreen << 8) | theBlue;
        }
    }
    inSurface->Unlock();
    return true;
}

bool RTSMouseOnSystemPointer()
{
    return sOnSystemPointer;
}

void RTSMouseDrawOwnPointer(bool inOwn, float inX, float inY)
{
    std::shared_ptr<RTSPointerPicture> thePicture;
    if (inOwn) {
        std::lock_guard<std::mutex> theLock(sShownPictureLock);
        thePicture = sShownPicture;
    }
    if (thePicture) {
        // (while the system's pointer is still shown over it, only the picture's opaque pixels: gx/GX.h)
        GXSetPointerOverlay(thePicture->mPixels.data(), thePicture->mWidth, thePicture->mHeight, inX, inY,
                            !sSystemPointerHidden);
        sOwnPointer = true;
    } else {
        sOwnPointer = false;
        GXSetPointerOverlay(NULL, 0, 0, 0.0f, 0.0f, false);
    }
}

// The system's pointer for a picture (shift mode: the overlay over it, as BeginFrame composes it) at the frame's
// scale -> NULL when it cannot be made. Under the render lock: the graphics thread draws from these surfaces
static void* RTSMakeSystemPointer(RTSMouse* inMouse, unsigned long inPointer, bool inShiftMode, float inScale)
{
    std::vector<uint32_t> thePixels, theOverlay;
    int theWidth = 0, theHeight = 0, theOverlayWidth = 0, theOverlayHeight = 0;
    inMouse->mRenderLock->Enter();
    bool theOK = RTSGetPointerPixels(inMouse->GetPointerSurface(inPointer), thePixels, theWidth, theHeight);
    if (theOK && inShiftMode)
        theOK = RTSGetPointerPixels(inMouse->GetPointerSurface(inMouse->mOverlay), theOverlay, theOverlayWidth,
                                    theOverlayHeight) && theOverlayWidth == theWidth && theOverlayHeight == theHeight;
    inMouse->mRenderLock->Leave();
    if (!theOK)
        return NULL;
    for (size_t i = 0; i < theOverlay.size(); i++)
        if (theOverlay[i] != 0)
            thePixels[i] = theOverlay[i];
    // (the picture's corner is where the game draws it: the pointer's position). The scaled picture is kept: the
    // game's own pointer over a frame is these pixels (RTSMouseDrawOwnPointer)
    std::shared_ptr<RTSPointerPicture> thePicture(new RTSPointerPicture);
    PlatCursorScaledSize(theWidth, theHeight, inScale, &thePicture->mWidth, &thePicture->mHeight);
    thePicture->mPixels.resize((size_t)thePicture->mWidth * thePicture->mHeight);
    PlatCursorScale(thePixels.data(), theWidth, theHeight, inScale, thePicture->mPixels.data());
    sSystemPictures[RTSSystemPointerKey(inPointer, inShiftMode)] = thePicture;
    return PlatCursorCreate(thePicture->mPixels.data(), thePicture->mWidth, thePicture->mHeight, 0, 0);
}

static void RTSDropSystemPointers()
{
    for (std::map<unsigned long, void*>::iterator i = sSystemPointers.begin(); i != sSystemPointers.end(); ++i) {
        if (i->second == NULL)
            continue;
        if (PlatCursorGetCurrent() == i->second)
            PlatCursorSet(NULL);   // (not destroyed while it is the pointer's shape)
        PlatCursorDestroy(i->second);
    }
    sSystemPointers.clear();
    sSystemPictures.clear();
}

void RTSMouse::UpdateSystemPointer()
{
    bool theIsTracked = gISMouse != NULL && !gISMouse->IsSuspended();
    void* theCursor = NULL;
#ifdef __ANDROID__
    // port (Android): no system pointer shows without a physical mouse; the game always draws its own, moved by the
    // touch controls' relative motion (src/Platform/SDL/PlatAndroid.cpp), as the empire_earth_next Android port does
    const bool kSystemPointer = false;
#else
    const bool kSystemPointer = true;
#endif
    if (kSystemPointer && theIsTracked && !gISMouse->IsPointerHeld() && !this->mIsFrozen) {
        const float theScale = GetPointerScale();
        const unsigned long theGeneration = sPointerGeneration;
        if (theScale != sSystemPointerScale || theGeneration != sSystemPointerGeneration) {
            RTSDropSystemPointers();
            sSystemPointerScale = theScale;
            sSystemPointerGeneration = theGeneration;
        }
        const unsigned long thePointer = (unsigned long)this->mPointer;
        const bool theShiftMode = this->mShiftMode;
        const unsigned long theKey = RTSSystemPointerKey(thePointer, theShiftMode);
        std::map<unsigned long, void*>::iterator theFound = sSystemPointers.find(theKey);
        if (theFound == sSystemPointers.end())
            theFound = sSystemPointers.insert(std::make_pair(theKey, RTSMakeSystemPointer(this, thePointer, theShiftMode,
                                                                                            theScale))).first;
        theCursor = theFound->second;
    }
    {
        // DEVIATION: the picture now shown, for the game's own pointer (RTSMouseDrawOwnPointer)
        std::map<unsigned long, std::shared_ptr<RTSPointerPicture> >::iterator thePicture =
            sSystemPictures.end();
        if (theCursor != NULL)
            thePicture = sSystemPictures.find(RTSSystemPointerKey((unsigned long)this->mPointer, this->mShiftMode));
        std::lock_guard<std::mutex> theLock(sShownPictureLock);
        sShownPicture = thePicture != sSystemPictures.end() ? thePicture->second : std::shared_ptr<RTSPointerPicture>();
    }
    if (theCursor != NULL) {
        if (PlatCursorGetCurrent() != theCursor)
            PlatCursorSet(theCursor);
        // DEVIATION: while the frames carry the game's own pointer (RTSMouseDrawOwnPointer) the system's is hidden,
        // once kOwnPointerShown of those frames have gone to the window; it is shown again as soon as they stop,
        // the last of them still on their way: one of the two is on the screen at every moment
        const bool theHide = sOwnPointer && GXPointerOverlayFrames() >= kOwnPointerShown;
        if (theHide == (PlatCursorIsShown() != 0))
            PlatCursorShow(theHide ? 0 : 1);
        sSystemPointerHidden = theHide;
    } else if (sOnSystemPointer && theIsTracked) {
        PlatCursorShow(0);   // the game draws its own again (a held pointer is hidden already)
    }
    sOnSystemPointer = theCursor != NULL;
}
// SYNTHETIC: EXE 0x51ab55   (wrapper)
// SYNTHETIC: EXE 0x51ab5f   (ctor)
// SYNTHETIC: EXE 0x51ab78   (registrar)
// SYNTHETIC: EXE 0x51ab84   (dtor)

// FUNCTION: EXE 0x51ab85
// Creates the mouse with its render and input locks and the desktop size: normal pointer, plus overlay, no surfaces
RTSMouse::RTSMouse()
{
    ESVERIFY_AT(TSScheduler::CreateCriticalSection(this->mRenderLock) == keseOK, 68);
    ESVERIFY_AT(TSScheduler::CreateCriticalSection(this->mInputLock) == keseOK, 69);
    int32_t theDesktopWidth = 0, theDesktopHeight = 0;
    PlatWindowGetDisplaySize(NULL, &theDesktopWidth, &theDesktopHeight);   // the desktop window's size
    this->mSensitivity = 1.0f;
    this->mCurrentSaveUnder = &this->mSaveUnder24;
    this->mDesktopHeight = theDesktopHeight;
    this->mDesktopWidth = theDesktopWidth;
    this->mPreviousSaveUnder = &this->mSaveUnder38;
    this->mWheel = 0;
    this->mPointer = 0;
    this->mOverlay = 8;
    this->mIsFrozen = false;
    this->mInFrame = false;
    this->mBA2 = false;
    this->mIsJustLoaded = true;
    this->mShiftMode = false;
    this->mCurrentSurface = NULL;
    this->mSaveUnder24.mSurface = NULL;
    this->mSaveUnder38.mSurface = NULL;
    for (unsigned long i = 0; i < 10; i++)
        this->mPointerSurfaces[i] = NULL;
}

// SYNTHETIC: EXE 0x51acbe
// (the scalar deleting destructor)

// FUNCTION: EXE 0x51acda
// Destroys the mouse's input and render locks
RTSMouse::~RTSMouse()
{
    TSScheduler::DestroyCriticalSection(this->mInputLock);
    TSScheduler::DestroyCriticalSection(this->mRenderLock);
}

// FUNCTION: EXE 0x51acf9
// Saves the screen under the pointer (at the frame's drawn position, clipped to the surface) into the current
// save-under record
// DEVIATION: the pointer's size is its art's times the frame's scale (GetPointerScale)
void RTSMouse::SaveUnder(GESurface* inSurface, const GE2DPoint& inOrigin)
{
    GERectangle theSource;
    GERectangle theDestination;
    long theX = UMFloor(this->mDrawnPosition.GetX());
    long theY = UMFloor(this->mDrawnPosition.GetY());
    long theWidth = (long)(this->mCurrentSurface->GetWidth() * sDrawnScale + 0.5f);
    long theHeight = (long)(this->mCurrentSurface->GetHeight() * sDrawnScale + 0.5f);
    if (theX + theWidth > (long)inSurface->GetWidth())
        theWidth = inSurface->GetWidth() - theX;
    if (theY + theHeight > (long)inSurface->GetHeight())
        theHeight = inSurface->GetHeight() - theY;
    theDestination.SetTop(0.0f);
    theDestination.SetLeft(0.0f);
    theDestination.SetBottom(theHeight);
    theDestination.SetRight(theWidth);
    theSource.SetTop(inOrigin.GetY() + theY);
    theSource.SetLeft(inOrigin.GetX() + theX);
    theSource.SetBottom(theSource.GetTop() + theHeight);
    theSource.SetRight(theSource.GetLeft() + theWidth);
    this->mCurrentSaveUnder->mRect = GERectangle(theX, theY, theX + theWidth, theY + theHeight);
    inSurface->CopyTo(this->mCurrentSaveUnder->mSurface, theSource, theDestination, false);
}

// FUNCTION: EXE 0x51ae5d
// Puts back the screen saved under the pointer from the previous record (windowed: the current one, unshifted);
// the first call after a load only clears the just-loaded flag; returns the copy's result
long RTSMouse::RestoreUnder(GESurface* inSurface, const GE2DPoint& inOrigin, bool inIsWindowed)
{
    GERectangle theSource;
    GERectangle theDestination;
    if (!this->mIsJustLoaded) {
        if (inIsWindowed) {
            this->mPreviousSaveUnder = this->mCurrentSaveUnder;
            theDestination = this->mPreviousSaveUnder->mRect;
        } else {
            theDestination = this->mPreviousSaveUnder->mRect;
            theDestination.SetLeft(theDestination.GetLeft() + inOrigin.GetX());
            theDestination.SetTop(theDestination.GetTop() + inOrigin.GetY());
            theDestination.SetRight(theDestination.GetRight() + inOrigin.GetX());
            theDestination.SetBottom(theDestination.GetBottom() + inOrigin.GetY());
        }
        theSource.SetTop(0.0f);
        theSource.SetLeft(0.0f);
        theSource.SetBottom(theDestination.GetBottom() - theDestination.GetTop());
        theSource.SetRight(theDestination.GetRight() - theDestination.GetLeft());
        return this->mPreviousSaveUnder->mSurface->CopyTo(inSurface, theSource, theDestination, false);
    }
    this->mIsJustLoaded = false;
    return 0;
}

// FUNCTION: EXE 0x51af52
// Returns the texture of pointer inIndex (NULL past the 10 pointers)
GESurface* RTSMouse::GetPointerSurface(unsigned long inIndex)
{
    return inIndex < 10 ? this->mPointerSurfaces[inIndex] : NULL;
}

// FUNCTION: EXE 0x51af66
// Loads a 32x32 TGA pointer texture from the texture path into a surface (created if needed), blue transparent;
// returns the first error of finding, loading and closing the file
long RTSMouse::LoadPointer(const char* inFile, GEScreen* inScreen, GESurface** ioSurface)
{
    GEVideoMode theMode = inScreen->GetCurrentMode();
    GESurfaceDescription theDescription;
    FSFileSpec* theFile = NULL;
    theDescription.mType = kSurfaceOffscreen;
    theDescription.mPixelFormat = theMode.mPixelFormat;
    theDescription.mSurfaceVolatility = 1;
    theDescription.mWidth = 0x20;
    theDescription.mHeight = 0x20;
    theDescription.m14 = 0;
    theDescription.mMipLevelCount = 0;
    theDescription.mPixelDepth = theMode.mBitCount;
    theDescription.mIs3DRenderable = false;
    theDescription.mIsTransparencyEnabled = true;
    if (*ioSurface == NULL)
        inScreen->CreateSurface(theDescription, ioSurface);
    // its .png in place of the .tga when the data has one (open formats)
    long theResult = GEFindTargaFile(inScreen->GetTextureManager()->GetTexturePath(), UString(inFile), theFile);
    // a missing pointer texture fails instead of being loaded through NULL
    if (theFile == NULL)
        return theResult != kErrorOK ? theResult : kErrorNotFound;
    // the load's result counts too (only the close's used to be returned)
    theResult = (*ioSurface)->Load(*theFile, kImageFileTGA);
    long theCloseResult = theFile->Close();
    if (theResult == kErrorOK)
        theResult = theCloseResult;
    delete theFile;
    (*ioSurface)->SetTransparencyColor(sTransparencyColor);
    return theResult;
}

// FUNCTION: EXE 0x51b02b
// Loads the 10 pointer textures and creates the two save-under surfaces on a screen; returns the first error
// DEVIATION: the save-under surfaces are kSaveUnderSize a side (GetPointerScale)
long RTSMouse::Load(GEScreen* inScreen)
{
    GEVideoMode theMode = inScreen->GetCurrentMode();
    GESurfaceDescription theDescription;
    long theResult = kErrorOK;
    for (unsigned long i = 0; i < 10 && theResult == kErrorOK; i++)
        theResult = this->LoadPointer(sPointerFiles[i], inScreen, &this->mPointerSurfaces[i]);
    if (theResult == kErrorOK) {
        theDescription.mIs3DRenderable = false;
        theDescription.mIsTransparencyEnabled = false;
        theDescription.mWidth = kSaveUnderSize;
        theDescription.mHeight = kSaveUnderSize;
        theDescription.mPixelFormat = theMode.mPixelFormat;
        theDescription.mPixelDepth = theMode.mBitCount;
        theDescription.mType = kSurfaceOffscreen;
        theDescription.mSurfaceVolatility = 0;
        theDescription.m14 = 0;
        theDescription.mMipLevelCount = 0;
        if (this->mSaveUnder24.mSurface == NULL) {
            theResult = inScreen->CreateSurface(theDescription, &this->mSaveUnder24.mSurface);

            ESVERIFY_AT(theResult == keseOK, 349);
        }
        if (this->mSaveUnder38.mSurface == NULL) {
            theResult = inScreen->CreateSurface(theDescription, &this->mSaveUnder38.mSurface);

            ESVERIFY_AT(theResult == keseOK, 356);
        }
    }
    this->mIsJustLoaded = true;
    sPointerGeneration++;   // DEVIATION: the system's pointers are made again of the new pictures
    return theResult;
}

// FUNCTION: EXE 0x51b131
// Draws the frame's pointer transparently over the current save-under rectangle, shifted by inOrigin
// DEVIATION: the part of the art drawn is the rectangle's size over the frame's scale (the whole art, unless the
// screen's edge cut the rectangle): the art is stretched over the rectangle
void RTSMouse::Draw(GESurface* inSurface, const GE2DPoint& inOrigin)
{
    GERectangle theSource;
    GERectangle theDestination;
    theDestination = this->mCurrentSaveUnder->mRect;
    theDestination.SetLeft(theDestination.GetLeft() + inOrigin.GetX());
    theDestination.SetTop(theDestination.GetTop() + inOrigin.GetY());
    theDestination.SetRight(theDestination.GetRight() + inOrigin.GetX());
    theDestination.SetBottom(theDestination.GetBottom() + inOrigin.GetY());
    theSource.SetTop(0.0f);
    theSource.SetLeft(0.0f);
    theSource.SetBottom((float)(long)((theDestination.GetBottom() - theDestination.GetTop()) / sDrawnScale + 0.5f));
    theSource.SetRight((float)(long)((theDestination.GetRight() - theDestination.GetLeft()) / sDrawnScale + 0.5f));
    this->mCurrentSurface->CopyTo(inSurface, theSource, theDestination, true);
}

// FUNCTION: EXE 0x51b1dd
// Starts a pointer frame: enters the render lock (EndFrame leaves it), takes the position and pointer (in shift mode
// the pointer with the overlay drawn over it, composed in spare slot 9) and swaps the save-under records
void RTSMouse::BeginFrame()
{
    this->mRenderLock->Enter();
    this->mInFrame = true;
    this->mDrawnPosition = this->mPosition;
    sDrawnScale = GetPointerScale();   // DEVIATION: the frame's scale
    this->mCurrentSurface = this->GetPointerSurface(this->mPointer);
    this->mCurrentSurface->Reference();
    if (this->mShiftMode) {
        GESurface* thePlus = this->GetPointerSurface(9);
        GESurface* thePointer = this->GetPointerSurface(this->mPointer);
        GESurface* theOverlay = this->GetPointerSurface(this->mOverlay);
        float theWidth = (float)this->mCurrentSurface->GetWidth();
        float theHeight = (float)this->mCurrentSurface->GetHeight();
        GERectangle theRect(0.0f, 0.0f, theWidth, theHeight);   // CopyTo takes non-const references: a named local
        if (thePointer->CopyTo(thePlus, theRect, theRect, false) == kErrorOK) {
            if (theOverlay->CopyTo(thePlus, theRect, theRect, true) == kErrorOK) {
                this->mCurrentSurface->Dereference();
                this->mCurrentSurface = thePlus;
                thePlus->Reference();
            }
        }
    }
    RTSMouseSaveUnder* theSaveUnder = this->mCurrentSaveUnder;
    this->mCurrentSaveUnder = this->mPreviousSaveUnder;
    this->mPreviousSaveUnder = theSaveUnder;
}

// FUNCTION: EXE 0x51b31c
// Keeps the pointer position inside the bounds (the right and bottom edges excluded)
void RTSMouse::ClampPosition()
{
    if (this->mPosition.GetX() < this->mBounds.GetLeft())
        this->mPosition.SetX(this->mBounds.GetLeft());
    else if (this->mPosition.GetX() >= this->mBounds.GetRight())
        this->mPosition.SetX(this->mBounds.GetRight() - 1.0f);
    if (this->mPosition.GetY() < this->mBounds.GetTop())
        this->mPosition.SetY(this->mBounds.GetTop());
    else if (this->mPosition.GetY() >= this->mBounds.GetBottom())
        this->mPosition.SetY(this->mBounds.GetBottom() - 1.0f);
}

// FUNCTION: EXE 0x51b373
// Releases the pointer textures, both save-under surfaces and the frame's pointer; returns 0
long RTSMouse::Release()
{
    for (unsigned long i = 0; i < 10; i++) {
        if (this->mPointerSurfaces[i] != NULL) {
            this->mPointerSurfaces[i]->Dereference();
            this->mPointerSurfaces[i] = NULL;
        }
    }
    if (this->mSaveUnder24.mSurface != NULL) {
        this->mSaveUnder24.mSurface->Dereference();
        this->mSaveUnder24.mSurface = NULL;
    }
    if (this->mSaveUnder38.mSurface != NULL) {
        this->mSaveUnder38.mSurface->Dereference();
        this->mSaveUnder38.mSurface = NULL;
    }
    if (this->mCurrentSurface != NULL) {
        this->mCurrentSurface->Dereference();
        this->mCurrentSurface = NULL;
    }
    return 0;
}

// FUNCTION: EXE 0x51b3cc
// DEVIATION: the pointer is where the system's pointer is, mapped from the window onto the whole screen and then
// kept in the bounds (a drag narrows them to the view), unless frozen. The original summed the raw mouse axes,
// scaled by bounds over desktop, the sensitivity and the smallest move seen: mSensitivity and the desktop size are
// no longer read. Reads the wheel (0 without one)
void RTSMouse::Update()
{
    ISEntity* theWheel = NULL;
    gISMouse->GetEntity(kMouseZAxis, theWheel);
    if (!this->mIsFrozen) {
        float theX, theY;
        if (gISMouse->GetPointer(theX, theY)) {
            this->mPosition.SetX((float)gGameWindow->GetWidth() * theX);
            this->mPosition.SetY((float)gGameWindow->GetHeight() * theY);
            this->ClampPosition();
        }
    }
    if (theWheel != NULL)
        this->mWheel = theWheel->GetValue();
    else
        this->mWheel = 0;
}

#ifdef __ANDROID__
// port (Android): the touch controls' motion moves the pointer as a mouse's raw motion moved it in the original
// (RTSMouse::Update of empire_earth_next, which its Android port kept): by (the bounds over the desktop times the
// Mouse Sensitivity, plus 1/16) times 4 game pixels for each pixel moved, the smallest move being a pixel. The bridge
// (src/Platform/SDL/PlatAndroid.cpp) keeps the pointer in window pixels: -> window pixels for each pixel moved,
// across and down, for a window inWindowWidth x inWindowHeight
extern "C" void EEAndroidPointerSpeed(int inWindowWidth, int inWindowHeight, float* outX, float* outY)
{
    *outX = *outY = 1.5f;   // (the default sensitivity's, before the mouse is made)
    if (gMouse == NULL || gMouse->mDesktopWidth == 0 || gMouse->mDesktopHeight == 0)
        return;
    float theBoundsWidth = gMouse->mBounds.GetRight() - gMouse->mBounds.GetLeft();
    float theBoundsHeight = gMouse->mBounds.GetBottom() - gMouse->mBounds.GetTop();
    if (theBoundsWidth <= 0.0f || theBoundsHeight <= 0.0f)
        return;
    float theGameX = (theBoundsWidth / (float)gMouse->mDesktopWidth * gMouse->mSensitivity + 0.0625f) * 4.0f;
    float theGameY = (theBoundsHeight / (float)gMouse->mDesktopHeight * gMouse->mSensitivity + 0.0625f) * 4.0f;
    *outX = theGameX * (float)inWindowWidth / theBoundsWidth;   // (game pixels back to the window's)
    *outY = theGameY * (float)inWindowHeight / theBoundsHeight;
}
#endif
