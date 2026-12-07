// Internal to the SDL platform files: what PlatCursor.cpp takes from PlatWindow.cpp.
#ifndef PLATFORM_SDL_PLATSDL_H
#define PLATFORM_SDL_PLATSDL_H

#include <SDL3/SDL.h>

float PlatSDLPixelsPerPoint(SDL_Window* inWindow);   // pixels in a point (the window system's unit) of the window
void PlatSDLSetError(const char* inText);            // the reason PlatWindowLastError gives

#endif
