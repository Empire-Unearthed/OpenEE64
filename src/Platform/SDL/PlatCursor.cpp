// Platform layer on SDL3: the mouse pointer's calls (include/platform/PlatWindow.h): shown or hidden, a system shape
// or the game's own picture. Android compiles src/Platform/Android/PlatAndroid.cpp's in their place: it has no system
// pointer, and the touch controls' overlay draws one.
#include <algorithm>
#include <stdint.h>

#include <SDL3/SDL.h>

#include "PlatSDL.h"
#include "platform/PlatWindow.h"

extern "C" void PlatCursorShow(int inShow)
{
    if (inShow)
        SDL_ShowCursor();
    else
        SDL_HideCursor();
}

extern "C" void PlatCursorSetSystem(PlatSystemCursor inCursor)
{
    static const SDL_SystemCursor kCursors[] = {SDL_SYSTEM_CURSOR_DEFAULT,   SDL_SYSTEM_CURSOR_POINTER,
                                                SDL_SYSTEM_CURSOR_TEXT,      SDL_SYSTEM_CURSOR_EW_RESIZE,
                                                SDL_SYSTEM_CURSOR_NS_RESIZE, SDL_SYSTEM_CURSOR_MOVE};
    static SDL_Cursor* sCursors[sizeof(kCursors) / sizeof(kCursors[0])];
    size_t theIndex = static_cast<size_t>(inCursor);
    if (theIndex >= sizeof(kCursors) / sizeof(kCursors[0]))
        theIndex = 0;
    if (!sCursors[theIndex])
        sCursors[theIndex] = SDL_CreateSystemCursor(kCursors[theIndex]);
    if (sCursors[theIndex])
        SDL_SetCursor(sCursors[theIndex]);
}

extern "C" void* PlatCursorCreate(const uint32_t* inBGRA, int inWidth, int inHeight, int inHotX, int inHotY)
{
    if (!inBGRA || inWidth <= 0 || inHeight <= 0)
        return NULL;
    // ARGB8888 is a packed format: each pixel one 0xAARRGGBB value, as the platform interface has them
    SDL_Surface* theSurface = SDL_CreateSurfaceFrom(inWidth, inHeight, SDL_PIXELFORMAT_ARGB8888,
                                                    const_cast<uint32_t*>(inBGRA), inWidth * 4);
    if (!theSurface) {
        PlatSDLSetError(SDL_GetError());
        return NULL;
    }
    // The pixels are the size the game's own pointer is drawn at, in the window's pixels. A cursor's surface is its
    // size at 100% display scale, in the window system's units (SDL_CreateColorCursor): where a unit is more than one
    // pixel (a Retina display, 2 pixels a point) these pixels would show as many times too large. There the cursor
    // is made at its size in units, with these pixels as its sharp image (SDL_AddSurfaceAlternateImage). Where a
    // unit is a pixel (Windows, an ordinary display) the cursor is these pixels as they are
    SDL_Window* theWindow = SDL_GetMouseFocus();
    if (!theWindow)
        theWindow = SDL_GetKeyboardFocus();
    float theDensity = theWindow ? PlatSDLPixelsPerPoint(theWindow) : 1.0f;
    if (theDensity > 1.0f) {
        int thePointWidth = std::max(1, (int)(inWidth / theDensity + 0.5f));
        int thePointHeight = std::max(1, (int)(inHeight / theDensity + 0.5f));
        SDL_Surface* thePoints = SDL_CreateSurface(thePointWidth, thePointHeight, SDL_PIXELFORMAT_ARGB8888);
        if (thePoints && SDL_BlitSurfaceScaled(theSurface, NULL, thePoints, NULL, SDL_SCALEMODE_LINEAR) &&
            SDL_AddSurfaceAlternateImage(thePoints, theSurface)) {
            SDL_Cursor* theCursor = SDL_CreateColorCursor(thePoints, (int)(inHotX / theDensity + 0.5f),
                                                          (int)(inHotY / theDensity + 0.5f));
            SDL_DestroySurface(thePoints);
            SDL_DestroySurface(theSurface);
            if (!theCursor)
                PlatSDLSetError(SDL_GetError());
            return theCursor;
        }
        SDL_DestroySurface(thePoints);   // (failed: the cursor as it is, at its size in units)
    }
    SDL_Cursor* theCursor = SDL_CreateColorCursor(theSurface, inHotX, inHotY);   // copies the pixels
    SDL_DestroySurface(theSurface);
    if (!theCursor)
        PlatSDLSetError(SDL_GetError());
    return theCursor;
}

extern "C" void PlatCursorSet(void* inCursor)
{
    SDL_SetCursor(inCursor ? static_cast<SDL_Cursor*>(inCursor) : SDL_GetDefaultCursor());
}

extern "C" void PlatCursorDestroy(void* inCursor)
{
    if (inCursor)
        SDL_DestroyCursor(static_cast<SDL_Cursor*>(inCursor));
}

extern "C" int PlatCursorIsShown(void)
{
    return SDL_CursorVisible() ? 1 : 0;
}

extern "C" void* PlatCursorGetCurrent(void)
{
    return SDL_GetCursor();
}

