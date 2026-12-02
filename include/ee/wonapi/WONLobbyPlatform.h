// The WONAPI GUI's backend on the platform layer (every system), in place of the original's Win32 GDI backend
// (WONLobbyGUIMS.h). The lobby is not a set of native windows any more: its windows are rectangles of one lobby
// surface the game shows in its own window.
//
//  - PlatWindowManager (the WindowManager) owns the event loop while the lobby runs: GetNextEvent waits for a
//    PlatInputEvent (platform/PlatWindow.h), translates it into WONAPI window events for the window under the
//    pointer / with the focus / with the mouse capture, and runs ProcessEvents (at least every 50 ms, the original's
//    window timer); Signal (any thread) wakes it with PlatWindowWake. After the events it paints the windows whose
//    root is invalid into their offscreen images and composites the visible windows, in z order, into the frame.
//  - PlatGUIWindow (the Window): a window without a parent fills the whole surface (the lobby's main window); a
//    window with a parent is placed in the surface, with a classic frame and caption unless its style has 0x20
//    (WS_POPUP: popups and borderless dialogs). Mouse coordinates are client pixels of the game window scaled to the
//    surface (client size vs surface size).
//  - Drawing: Graphics, images and fonts draw into software surfaces (WONSurface.h, 32-bit 0x00RRGGBB, B G R x in
//    memory) with GDI's rules (end points, rectangle edges, text cell, mask blits); text through platform/PlatFont.h
//    (Windows-1252: other characters show as '?').
//  - The scale: the lobby lays itself out in its own pixels (the surface's), and what it draws is drawn at a scale
//    (PlatGUIGetScale): an image made to be drawn into has a surface of its size times the scale, the graphics'
//    hooks map each coordinate onto it as it is drawn, a font is made at its size times the scale and measured
//    back into the lobby's pixels, and a picture (an image made of raw pixels, at scale 1) is enlarged smoothly as
//    it is copied. So text is drawn at the size it is shown at, whatever the scale. At scale 1 everything is as
//    it was.
//
// The game's side (EELobbyInterface.cpp, RTSGraphics::RenderLobby) uses only the "game interface" below.
// Threads: everything runs on the UI thread (the thread that created the manager, the window system's thread) except
// Signal, SetSurfaceSize and LockFrame/UnlockFrame, which any thread may call. Lock order: the game's EELobbyLock,
// then the frame lock.
#ifndef EE_WONAPI_WONLOBBYPLATFORM_H
#define EE_WONAPI_WONLOBBYPLATFORM_H

#include <stdint.h>
#include <math.h>
#include <string>
#include <vector>
#include "platform/PlatWindow.h"
#include "platform/PlatThread.h"
#include "ee/wonapi/WONLobbyGUI.h"
#include "ee/wonapi/WONSurface.h"

struct PlatFont;

namespace WONAPI {

class PlatGUIWindow;

class PlatWindowManager : public WindowManager {
public:
    // ---- game interface (stable)
    typedef void (*EventForwardFunc)(const PlatInputEvent& inEvent);
    typedef bool (*KeyFilterFunc)(const PlatInputEvent& inEvent);
    // Creates the manager (it becomes the default window manager) on the UI thread; the standard cursors are set.
    PlatWindowManager();
    virtual ~PlatWindowManager();
    // The lobby surface's size in pixels (the frame LockFrame returns; the screen the windows live on). Windows
    // without a parent follow it. Any thread: applied at once on the UI thread, otherwise at the next GetNextEvent.
    // The size is the frame's; at a scale other than 1 the surface the windows live on is the size over the scale
    // (rounded up), and they are drawn at the scale (PlatGUIGetScale)
    void SetSurfaceSize(int inWidth, int inHeight, float inScale = 1.0f);
    // The last composited frame: 32-bit pixels 0xFFRRGGBB (B, G, R, 0xFF in memory), inPitch bytes per row, and a
    // serial that changes with every new frame -> false when nothing was composited yet (nothing to unlock then).
    // Holds the frame lock until UnlockFrame: copy the pixels out and unlock. Any thread.
    bool LockFrame(const uint32_t*& outPixels, int& outWidth, int& outHeight, int& outPitch, uint32_t& outSerial);
    void UnlockFrame();
    // The platform events the game must still see while the lobby owns the event loop: QUIT, CLOSE, RESIZED,
    // MINIMIZED, RESTORED, FOCUS_GAINED, FOCUS_LOST, EXPOSED, and KEY_DOWN/KEY_UP when they go to a window that
    // forwards its keys (PlatGUIWindow::mForwardKeyMsgToParent; the original sent them to the game window). Called
    // on the UI thread, after the lobby handled the event. NULL: none.
    void SetEventForward(EventForwardFunc inFunc);
    // The game's own keystrokes while the lobby owns the event loop (full screen or a window): asked of every
    // KEY_DOWN before any window of the lobby sees it, on the UI thread; true: the keystroke was the game's and no
    // window gets it. NULL: none.
    void SetKeyFilter(KeyFilterFunc inFunc);

    // ---- WindowManager
    virtual void GetNextEvent();
    virtual bool SetScreenResolutionHook(int inWidth, int inHeight);
    virtual void GetScreenResolutionHook(int& outWidth, int& outHeight);
    virtual void Signal();
    virtual void GetScreenRect(WONRectangle& outRect);
    virtual void GetSystemColorScheme();

    // ---- backend (PlatGUIWindow)
    void AddPlatWindow(PlatGUIWindow* inWindow);
    void RemovePlatWindow(PlatGUIWindow* inWindow);
    void BringToFront(PlatGUIWindow* inWindow);
    void SetFocusWindow(PlatGUIWindow* inWindow);
    void SetCaptureWindow(PlatGUIWindow* inWindow) { this->mCaptureWindow = inWindow; }
    PlatGUIWindow* GetCaptureWindow() { return this->mCaptureWindow; }
    PlatGUIWindow* GetFocusWindow() { return this->mPlatFocusWindow; }
    // the topmost visible window whose window rectangle holds the surface point (WindowFromPoint)
    PlatGUIWindow* WindowFromPoint(int inX, int inY);
    bool GetMousePosition(int& outX, int& outY) { outX = this->mMouseX; outY = this->mMouseY; return this->mHaveMouse; }
    void SetDirty() { this->mDirty = true; }
    int GetSurfaceWidth() const { return this->mSurfaceWidth; }
    int GetSurfaceHeight() const { return this->mSurfaceHeight; }
    PlatWindow* GetPlatWindow() { return this->mPlatWindow; }
    const PlatFont* GetCaptionFont();
    // paints every window whose root is invalid, then composites when anything changed
    void PaintAndComposite();

protected:
    void ApplySurfaceSize(int inWidth, int inHeight, float inScale);
    void HandlePlatEvent(const PlatInputEvent& inEvent);
    void HandleMouse(const PlatInputEvent& inEvent);
    void HandleKey(const PlatInputEvent& inEvent);
    void Composite();
    void ScaleToSurface(const PlatInputEvent& inEvent, int& ioX, int& ioY);

    PlatMutex* mFrameMutex;                     // the frame, its size and serial, the pending surface size
    std::vector<uint32_t> mFrame;
    int mFrameWidth, mFrameHeight;
    uint32_t mFrameSerial;
    int mPendingWidth, mPendingHeight;          // a SetSurfaceSize from another thread (0: none)
    float mPendingScale;
    int mSurfaceWidth, mSurfaceHeight;          // the surface the windows live on, in the lobby's pixels
    int mDeviceWidth, mDeviceHeight;            // the frame's size: the surface at the scale
    float mCaptionFontScale;                    // the scale mCaptionFont was made at
    volatile int32_t mWakePending;             // Signals since the loop last ran (PlatAtomicIncrement)
    EventForwardFunc mEventForward;
    KeyFilterFunc mKeyFilter = NULL;
    std::vector<PlatGUIWindow*> mZOrder;        // bottom to top
    PlatGUIWindow* mPlatFocusWindow;            // the window with the keyboard focus (WM_SETFOCUS's)
    PlatGUIWindow* mCaptureWindow;
    PlatGUIWindow* mDragWindow;                 // a framed window dragged by its caption
    int mDragOffsetX, mDragOffsetY;
    bool mAppActive;                            // the game window has the system's focus
    bool mDirty;                                // composite at the next opportunity
    int mMouseX, mMouseY;                       // the pointer in surface pixels
    bool mHaveMouse;
    PlatWindow* mPlatWindow;                    // the game window (from its events)
    uint32_t mLastProcessTick;
    PlatFont* mCaptionFont;
};

// A WONAPI window on the lobby surface (MSWindow's replacement; CreateNativeWindow makes one).
class PlatGUIWindow : public Window {
public:
    PlatGUIWindow();
    virtual ~PlatGUIWindow();
    virtual SmartPtr<Font> PlatformGetFont(const FontDescriptor& inDescriptor);
    virtual bool IdleUpdate();
    virtual void TimerEvent(DWORD inElapsed);
    virtual void PlatformSetTitle();
    virtual void PlatformSetIcon();
    virtual void PlatformSetCursor(Cursor* inCursor);
    virtual void PlatformShowNativeCursor(bool inShow);
    virtual void PlatformShow(bool inShow);
    virtual void PlatformMinimize(bool inMinimize);
    virtual void PlatformSetTopMost(bool inTopMost);
    virtual void PlatformClose();
    virtual void Create(const WONRectangle& inRect);
    virtual void SetPosSize(int inX, int inY, int inWidth, int inHeight);
    virtual void GetRect(WONRectangle& outRect, bool inClientArea);
    virtual void PlatformSetFocus();
    virtual void PlatformSetMouseCapture(bool inOn);
    virtual bool PlatformIsVisible();

    void SetMinimizeOnAltTab(bool inMinimize) { this->mMinimizeOnAltTab = inMinimize; }
    void SetForwardKeyMsgToParent(bool inForward) { this->mForwardKeyMsgToParent = inForward; }
    // the window fills the surface (no parent): no frame, the surface's size, never moved
    bool FillsSurface() const { return this->mParent == NULL; }
    bool HasFrame() const { return this->mParent != NULL && !(this->mStyle & 0x20); }
    void GetClientRect(WONRectangle& outRect);
    void FollowSurface();                       // a window that fills the surface takes its new size
    void Rescale();                             // a new offscreen image, at the scale of now, and a repaint
    void OnPaint();                             // repaints an invalid root into the offscreen image
    void QueueMouse(int inType, int inSurfaceX, int inSurfaceY, int inMod, int inButtonOrAmount);
    PlatWindowManager* GetPlatManager();

    int mX, mY, mWidth, mHeight;                // the window rectangle in surface pixels (frame included)
    bool mVisible;
    bool mTopMost;
    bool mRegistered;
    bool mMinimizeOnAltTab;
    bool mForwardKeyMsgToParent;
};

// The factory the WONAPI code uses where the original said `new MSWindow`.
Window* CreateNativeWindow();

// ---- drawing (backend internals)

// The scale the lobby is drawn at: device pixels to one of the lobby's (PlatWindowManager::SetSurfaceSize sets it).
// A surface's scale is its image's: the lobby's when the image was made to be drawn into, 1 for a picture, and 1
// for a surface that is no image's. PlatGUIScaled: a coordinate of the lobby's as a device coordinate; a span from
// a to b is the device pixels from Scaled(a) up to Scaled(b), so that neighbours share their edge at every scale
float PlatGUIGetScale();
void PlatGUISetScale(float inScale);
float PlatSurfaceGetScale(const SurfaceBase* inSurface);
void PlatSurfaceSetScale(const SurfaceBase* inSurface, float inScale);   // 0 forgets the surface
// A place left of or above the origin is the opposite of its mirror's, so what is copied out of a surface at -x
// (BackgroundGrabber::Paint) goes back at x to the pixels it came from
inline int PlatGUIScaled(int inValue, float inScale)
{
    if (inScale == 1.0f)
        return inValue;
    return inValue < 0 ? -(int)floor(-inValue * (double)inScale + 0.5) : (int)floor(inValue * (double)inScale + 0.5);
}
// The pointer's scale (the game's Cursor Scale: EELobbyFitSurface): a cursor made of pixels is that many times its
// art's size (PlatCursor::Apply)
float PlatGUIGetPointerScale();
void PlatGUISetPointerScale(float inScale);
// A picture stretched over inWidth x inHeight of the lobby's pixels, as an image at the lobby's scale: resampled
// once, from the picture's pixels to the device's (NULL: not a platform image)
SmartPtr<NativeImage> PlatGUIStretchImage(NativeImage* inImage, int inWidth, int inHeight);
// Whether the image's surface is at the lobby's scale of now
bool PlatGUIImageAtScale(Image* inImage);
// The game's own art for the lobby's skin. The skin's sheets of controls and frames are the game's art cut to the
// lobby's cells and reduced to 256 colours with a pixel there or not; a sheet that is decoded gets the game's
// pixels back over it, cell for cell and piece for piece, at their colours and with their soft edges.
// PlatGUISetSkinTexture gives a texture of the game's by its name ("uicontrols", "eegenericback",
// "eegenericback_gold"; pixels 0xAARRGGBB, top row first); PlatGUISkinPatch returns the raw image of the file
// at the path with that art in it (the image given, when the file is not one of the sheets or the art is missing)
void PlatGUISetSkinTexture(const char* inName, const uint32_t* inPixels, int inWidth, int inHeight);
bool PlatGUISkinWants(const char* inPath);
SmartPtr<RawImage> PlatGUISkinPatch(const char* inPath, RawImage* inImage);

// Graphics on a DisplayContext's surface (MSGraphics' replacement): GDI's results per hook
class PlatGraphics : public Graphics {
public:
    PlatGraphics();
    virtual ~PlatGraphics();
    virtual void Attach(DisplayContext* inContext);
    virtual void Detach();
    virtual void SetColorHook();
    virtual DWORD GetPixelHook(int x, int y);
    virtual void SetPixelHook(int x, int y, DWORD inColor);
    virtual void DrawLineHook(int x1, int y1, int x2, int y2);
    virtual void DrawRectHook(int x, int y, int width, int height);
    virtual void DrawDottedRectHook(int x, int y, int width, int height);
    virtual void FillRectHook(int x, int y, int width, int height);
    virtual bool BlendSupported();
    virtual void FillRectBlendHook(int x, int y, int width, int height, int inBlendAmount);
    virtual void DrawPolygonHook(POINT* inPoints, int inCount);
    virtual void FillPolygonHook(POINT* inPoints, int inCount);
    virtual void DrawEllipseHook(int x, int y, int width, int height);
    virtual void FillEllipseHook(int x, int y, int width, int height);
    virtual void DrawArcHook(int x, int y, int width, int height, int inStartAngle, int inArcAngle);
    virtual void ClearClipRectHook();
    virtual void SetClipRectHook(int x, int y, int width, int height);
    SurfaceBase* PrepareSurface();          // the surface with the current colour, NULL when there is none
    SurfaceBase* mSurface;                  // the context's, borrowed
};

// a 1-bit mask (RawImage1's rows: MSB first, rows padded to 4 bytes); a set bit is a transparent pixel
class PlatNativeMask : public NativeMask {
public:
    PlatNativeMask(DisplayContext* inContext, int inWidth, int inHeight, int inBytesPerRow, const unsigned char* inBits);
    virtual ~PlatNativeMask();
    bool IsTransparent(int x, int y) const
    { return (this->mBits[(size_t)y * this->mBytesPerRow + (x >> 3)] & (0x80 >> (x & 7))) != 0; }
    int mWidth, mHeight, mBytesPerRow;
    std::vector<unsigned char> mBits;
};

// a 32-bit image in a software surface (MSNativeImage's replacement: a device-dependent bitmap)
class PlatNativeImage : public NativeImage {
public:
    // cleared to black. inScale: the surface's device pixels to one of the image's (0: the lobby's scale, an image
    // to be drawn into; 1: a picture, as large as its raw pixels)
    PlatNativeImage(DisplayContext* inContext, int inWidth, int inHeight, float inScale = 0.0f);
    virtual ~PlatNativeImage();
    virtual Graphics* PlatformGetGraphics();
    virtual void Draw(DisplayContext* inContext, int x, int y, int left, int top, int width, int height);
    virtual SmartPtr<RawImage32> GetRaw();
    virtual SmartPtr<Image> Duplicate();
    virtual SmartPtr<NativeIcon> GetIcon();
    SmartPtr<Cursor> GetCursor(int inHotX, int inHotY);
    uint32_t* GetPixels();                      // the surface's: device pixels (mScale)
    int GetPitchPixels();
    SmartPtr<SurfaceBase> mSurface;
    float mScale;
    // how much of each pixel of the surface is there, 0 to 255 (empty: the mask says, or all of it). A picture
    // whose raw pixels have alphas between none and all has it (RawImage32::CreateNativeImage), and is drawn
    // blended by it: soft edges, where GDI's mask had a pixel or not
    std::vector<unsigned char> mAlpha;
};

class PlatNativeIcon : public NativeIcon {
public:
    PlatNativeIcon(DisplayContext* inContext, NativeImage* inImage) : NativeIcon(inContext), mImage(inImage) {}
    virtual ~PlatNativeIcon();
    SmartPtr<NativeImage> mImage;
};

// a pointer shape: one of the system's, or pixels (0xAARRGGBB) made into a platform cursor on first use
class PlatCursor : public Cursor {
protected:
    virtual ~PlatCursor();
public:
    explicit PlatCursor(PlatSystemCursor inSystem);
    PlatCursor(const uint32_t* inPixels, int inWidth, int inHeight, int inHotX, int inHotY);
    virtual Cursor* GetNative() { return this; }
    void Apply();                           // makes it the pointer's shape (UI thread)
    // Its picture replaced by inWidth x inHeight pixels (0xAARRGGBB): every holder of the cursor shows the new one,
    // made at its next Apply (UI thread)
    void SetPixels(const uint32_t* inPixels, int inWidth, int inHeight, int inHotX, int inHotY);
    static void Reapply();                  // the shape of now again, at the pointer's scale of now (UI thread)
    float mHandleScale;                     // the pointer's scale mHandle was made at
    bool mIsSystem;
    PlatSystemCursor mSystem;
    std::vector<uint32_t> mPixels;
    int mWidth, mHeight, mHotX, mHotY;
    void* mHandle;                          // PlatCursorCreate's
    bool mFailed;
};

// a font on platform/PlatFont.h (MSFont's replacement)
class PlatGUIFont : public Font {
public:
    PlatGUIFont(DisplayContext* inContext, const FontDescriptor& inDescriptor);
    virtual ~PlatGUIFont();
    virtual void PrepareContext(DisplayContext* inContext);
    virtual void DrawString(DisplayContext* inContext, const GUIString& inText, unsigned short inOffset,
                            unsigned short inLength, int x, int y);
    virtual int GetStringWidth(const GUIString& inText, unsigned short inOffset, unsigned short inLength);
    virtual int GetCharacterWidth(int inChar);
    virtual int GetHeight();
    virtual int GetAscent();
    virtual int GetDescent();
    void Make();                                // makes mFont and the metrics at the lobby's scale of now
    void Sync();                                // makes them again when the lobby's scale has changed
    const PlatFont* GetFontAt(float inScale);   // the font for a surface of that scale
    PlatFont* mFont;                            // at mScale
    float mScale;
    PlatFont* mOtherFont;                       // at mOtherScale: for a surface of another scale (a picture)
    float mOtherScale;
    int mHeight, mAscent, mDescent;             // in the lobby's pixels
};

// wide text (GUIString) -> the game's text (its code page: platform/PlatString.h)
std::string PlatGUIToText(const wchar_t* inText, unsigned short inLength);

} // namespace WONAPI

#endif
