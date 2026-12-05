// Android glue (compiled for android-arm64 only): the entry SDLActivity calls, and the JNI input bridge the Java
// touch-controls overlay (android/java/net/eenext/aoc/controls) drives. The bridge pushes ordinary SDL events, so
// PlatWindow.cpp translates them exactly like mouse and keyboard events from a desktop.
#ifdef __ANDROID__

#include <jni.h>
#include <limits.h>
#include <SDL3/SDL.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <atomic>
#include <mutex>
#include <vector>
#include <android/log.h>
#include <pthread.h>
#include <stdio.h>
#include <unistd.h>

#include "platform/PlatPath.h"
#include "platform/PlatWindow.h"

extern "C" int main(int argc, char** argv);
extern "C" void EEAndroidPointerSpeed(int inWindowWidth, int inWindowHeight, float* outX, float* outY);   // RTSMouse.cpp

// SDL's internal input entry points (SDL_mouse_c.h, SDL_keyboard_c.h, SDL_android.h; SDL is linked in statically).
// Unlike SDL_PushEvent they also update the state the game polls (SDL_GetMouseState for edge scrolling and the
// cursor, SDL_GetKeyboardState for held keys), exactly as SDL's own Android mouse and keyboard code does.
#define SDL_DEFAULT_MOUSE_ID 1      // as in SDL_mouse_c.h
#define SDL_DEFAULT_KEYBOARD_ID 1   // as in SDL_keyboard_c.h
extern "C" {
void SDL_SendMouseMotion(Uint64 timestamp, SDL_Window* window, SDL_MouseID mouseID, bool relative, float x, float y);
void SDL_SendMouseButton(Uint64 timestamp, SDL_Window* window, SDL_MouseID mouseID, Uint8 button, bool down);
void SDL_SendMouseWheel(Uint64 timestamp, SDL_Window* window, SDL_MouseID mouseID, float x, float y,
                        SDL_MouseWheelDirection direction);
bool SDL_SendKeyboardKey(Uint64 timestamp, SDL_KeyboardID keyboardID, int rawcode, SDL_Scancode scancode, bool down);
void SDL_SendKeyboardText(const char* text);
void Android_LockActivityMutex(void);
void Android_UnlockActivityMutex(void);
}

// stdout and stderr go nowhere in an app: a thread copies them to the log, line by line (tag "EE"). Rust's panic
// messages (wgpu-native) and the game's own reports arrive there
static void* EECopyOutputToLog(void* inPipe)
{
    int theRead = (int)(intptr_t)inPipe;
    char theLine[1024];
    size_t theUsed = 0;
    for (;;) {
        char theChar;
        ssize_t n = read(theRead, &theChar, 1);
        if (n <= 0)
            break;
        if (theChar != '\n' && theUsed < sizeof(theLine) - 1) {
            theLine[theUsed++] = theChar;
            continue;
        }
        theLine[theUsed] = 0;
        __android_log_write(ANDROID_LOG_INFO, "EE", theLine);
        theUsed = 0;
        if (theChar != '\n')
            theLine[theUsed++] = theChar;
    }
    return NULL;
}

static void EERedirectOutputToLog()
{
    int thePipe[2];
    if (pipe(thePipe) != 0)
        return;
    setvbuf(stdout, NULL, _IOLBF, 0);
    setvbuf(stderr, NULL, _IONBF, 0);
    dup2(thePipe[1], STDOUT_FILENO);
    dup2(thePipe[1], STDERR_FILENO);
    pthread_t theThread;
    if (pthread_create(&theThread, NULL, EECopyOutputToLog, (void*)(intptr_t)thePipe[0]) == 0)
        pthread_detach(theThread);
}

// SDLActivity loads libmain.so and calls this by name (SDL_main). The game's own main stays unchanged.
extern "C" __attribute__((visibility("default"))) int SDL_main(int argc, char** argv)
{
    EERedirectOutputToLog();
    setenv("EE_GX_LOG", "1", 0);   // the renderer's reports (and wgpu's errors) to the log too
    // the data root is the app's external files folder (/sdcard/Android/data/<package>/files): adb push reaches it
    // with no permission. EE_DATA_ROOT set by the launcher wins.
    if (!getenv("EE_DATA_ROOT")) {
        const char* thePath = SDL_GetAndroidExternalStoragePath();
        if (thePath && *thePath)
            setenv("EE_DATA_ROOT", thePath, 1);
    }
    // The game's paths are Windows paths with a case-insensitive lookup, which lists each parent folder. Android 11
    // forbids listing .../Android/data, so the game's C: volume is the data root itself: every game path then starts
    // inside a folder the app may list ("C:\Data\db\...").
    if (const char* theRoot = getenv("EE_DATA_ROOT")) {
        char theReal[PATH_MAX + 1];
        PlatPathSetVolumeRoot('C', realpath(theRoot, theReal) ? theReal : theRoot);
    }
    SDL_SetHint(SDL_HINT_ENABLE_SCREEN_KEYBOARD, "0");   // the game starts text input at launch: no Android keyboard
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");  // touches belong to the Java overlay, never become the mouse
    // landscape only: with no hint SDL asks for any orientation for a resizable window (FULL_USER, over the
    // manifest's sensorLandscape), so a phone held upright at start gives a portrait window (and the cursor speed
    // and the screen's size taken from it)
    SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight");
    return main(argc, argv);
}

namespace {

std::atomic<float> sCursorX{-1.0f};   // negative: not placed yet, the first use puts it at the window's centre
std::atomic<float> sCursorY{-1.0f};

SDL_Window* FocusWindow(int* outW, int* outH)
{
    SDL_Window* theWindow = SDL_GetKeyboardFocus();
    if (!theWindow) {
        int theCount = 0;
        SDL_Window** theWindows = SDL_GetWindows(&theCount);
        if (theWindows && theCount > 0)
            theWindow = theWindows[0];
        SDL_free(theWindows);
    }
    *outW = 1;
    *outH = 1;
    if (theWindow)
        SDL_GetWindowSize(theWindow, outW, outH);
    return theWindow;
}

// the Java UI thread calls in; SDL's own Android input holds the activity mutex the same way
struct ActivityLock {
    ActivityLock() { Android_LockActivityMutex(); }
    ~ActivityLock() { Android_UnlockActivityMutex(); }
};

void PlaceCursor(int w, int h)
{
    if (sCursorX.load() < 0) {   // start where a player expects the cursor: the middle, not the corner
        sCursorX.store(w * 0.5f);
        sCursorY.store(h * 0.5f);
    }
}

}   // namespace

extern "C" {

// NativeInput.key(String sdlName, boolean down): SDL scancode names ("A", "Left Ctrl", "Return", "F5", "Up" ...)
JNIEXPORT void JNICALL Java_net_eenext_aoc_controls_NativeInput_key(JNIEnv* env, jclass, jstring inName, jboolean inDown)
{
    const char* theName = env->GetStringUTFChars(inName, nullptr);
    SDL_Scancode theCode = theName ? SDL_GetScancodeFromName(theName) : SDL_SCANCODE_UNKNOWN;
    if (theName)
        env->ReleaseStringUTFChars(inName, theName);
    if (theCode == SDL_SCANCODE_UNKNOWN)
        return;
    ActivityLock theLock;
    SDL_SendKeyboardKey(0, SDL_DEFAULT_KEYBOARD_ID, 0, theCode, inDown);   // also keeps SDL's key and modifier state
}

// NativeInput.button(int sdlButton, boolean down): 1 left, 2 middle, 3 right
JNIEXPORT void JNICALL Java_net_eenext_aoc_controls_NativeInput_button(JNIEnv*, jclass, jint inButton, jboolean inDown)
{
    ActivityLock theLock;
    int w, h;
    SDL_Window* theWindow = FocusWindow(&w, &h);
    if (!theWindow)
        return;
    PlaceCursor(w, h);
    if (!SDL_GetWindowRelativeMouseMode(theWindow))   // in relative mode a position would read as a jump
        SDL_SendMouseMotion(0, theWindow, SDL_DEFAULT_MOUSE_ID, false, sCursorX.load(), sCursorY.load());
    SDL_SendMouseButton(0, theWindow, SDL_DEFAULT_MOUSE_ID, (Uint8)inButton, inDown);
}

// NativeInput.move(float dx, float dy): relative motion; the cursor stays inside the window
JNIEXPORT void JNICALL Java_net_eenext_aoc_controls_NativeInput_move(JNIEnv*, jclass, jfloat inDX, jfloat inDY)
{
    ActivityLock theLock;
    int w, h;
    SDL_Window* theWindow = FocusWindow(&w, &h);
    if (!theWindow)
        return;
    PlaceCursor(w, h);
    // OpenEE64 reads the pointer as an absolute position (ISMouse::GetPointer): the bridge keeps it, moved by the
    // deltas and kept inside the window. While the game holds the pointer (relative mode) the raw deltas go as they are
    bool theRelative = SDL_GetWindowRelativeMouseMode(theWindow);
    if (theRelative) {
        // the game reads whole pixels (PlatWindow truncates xrel): carry the fractions so slow moves add up
        static float sRestX = 0.0f, sRestY = 0.0f;
        sRestX += inDX;
        sRestY += inDY;
        float theStepX = truncf(sRestX), theStepY = truncf(sRestY);
        sRestX -= theStepX;
        sRestY -= theStepY;
        if (theStepX != 0.0f || theStepY != 0.0f)
            SDL_SendMouseMotion(0, theWindow, SDL_DEFAULT_MOUSE_ID, true, theStepX, theStepY);
    }
    if (theRelative)
        return;   // OpenEE64: relative mode only while the pointer is held (free look, grab scroll); it stays put
    // the speed empire_earth_next's relative pointer had: the original's mouse formula with the Mouse Sensitivity
    float theSpeedX = 1.0f, theSpeedY = 1.0f;
    EEAndroidPointerSpeed(w, h, &theSpeedX, &theSpeedY);
    float theX = sCursorX.load() + inDX * theSpeedX;
    float theY = sCursorY.load() + inDY * theSpeedY;
    theX = theX < 0 ? 0 : (theX > (float)(w - 1) ? (float)(w - 1) : theX);
    theY = theY < 0 ? 0 : (theY > (float)(h - 1) ? (float)(h - 1) : theY);
    sCursorX.store(theX);
    sCursorY.store(theY);
    if (!theRelative)
        SDL_SendMouseMotion(0, theWindow, SDL_DEFAULT_MOUSE_ID, false, theX, theY);
}

JNIEXPORT void JNICALL Java_net_eenext_aoc_controls_NativeInput_wheel(JNIEnv*, jclass, jfloat inDelta)
{
    ActivityLock theLock;
    int w, h;
    SDL_Window* theWindow = FocusWindow(&w, &h);
    if (theWindow)
        SDL_SendMouseWheel(0, theWindow, SDL_DEFAULT_MOUSE_ID, 0.0f, inDelta, SDL_MOUSEWHEEL_NORMAL);
}

JNIEXPORT void JNICALL Java_net_eenext_aoc_controls_NativeInput_text(JNIEnv* env, jclass, jstring inText)
{
    const char* theText = env->GetStringUTFChars(inText, nullptr);
    if (!theText)
        return;
    {
        ActivityLock theLock;
        SDL_SendKeyboardText(theText);
    }
    env->ReleaseStringUTFChars(inText, theText);
}

// ---- the pointer: Android shows no system pointer without a physical mouse, so the platform's pointer calls (the
// game's and the lobby's, as on a desktop: RTSMouse::UpdateSystemPointer, PlatCursor in WONGUI) keep its shape here
// and the touch controls' overlay draws it at the screen's own rate (android/java/.../controls/CursorView.java),
// whatever the game's frame rate. The cursor's pixels are the size the game draws its pointer at, in window pixels.

struct AndroidCursor {
    std::vector<uint32_t> mPixels;   // 0xAARRGGBB, not premultiplied (as Android's ARGB_8888 colours)
    int mWidth, mHeight, mHotX, mHotY;
};

static std::mutex sCursorLock;
static AndroidCursor* sCursor;   // NULL: a system cursor (the overlay's own arrow)
static bool sCursorShown = true;
static int sCursorChanges;       // each change of shape or visibility (the overlay fetches the picture again)

void PlatCursorShow(int inShow)
{
    std::lock_guard<std::mutex> theLock(sCursorLock);
    if (sCursorShown != (inShow != 0)) {
        sCursorShown = inShow != 0;
        sCursorChanges++;
    }
}

void PlatCursorSetSystem(PlatSystemCursor)
{
    std::lock_guard<std::mutex> theLock(sCursorLock);
    if (sCursor != NULL) {
        sCursor = NULL;
        sCursorChanges++;
    }
}

void* PlatCursorCreate(const uint32_t* inBGRA, int inWidth, int inHeight, int inHotX, int inHotY)
{
    if (!inBGRA || inWidth <= 0 || inHeight <= 0)
        return NULL;
    AndroidCursor* theCursor = new AndroidCursor;
    theCursor->mPixels.assign(inBGRA, inBGRA + (size_t)inWidth * inHeight);
    theCursor->mWidth = inWidth;
    theCursor->mHeight = inHeight;
    theCursor->mHotX = inHotX;
    theCursor->mHotY = inHotY;
    return theCursor;
}

void PlatCursorSet(void* inCursor)
{
    std::lock_guard<std::mutex> theLock(sCursorLock);
    if (sCursor != inCursor) {
        sCursor = static_cast<AndroidCursor*>(inCursor);
        sCursorChanges++;
    }
}

void PlatCursorDestroy(void* inCursor)
{
    std::lock_guard<std::mutex> theLock(sCursorLock);
    if (sCursor == inCursor) {
        sCursor = NULL;
        sCursorChanges++;
    }
    delete static_cast<AndroidCursor*>(inCursor);
}

int PlatCursorIsShown(void)
{
    std::lock_guard<std::mutex> theLock(sCursorLock);
    return sCursorShown ? 1 : 0;
}

void* PlatCursorGetCurrent(void)
{
    std::lock_guard<std::mutex> theLock(sCursorLock);
    return sCursor;
}

// NativeInput.cursor(float[] out) -> the count of shape changes; out = {x, y, shown, window width, window height}, the
// position and the size in window pixels. Not shown while the game holds the pointer (relative mode) or has no window
JNIEXPORT jint JNICALL Java_net_eenext_aoc_controls_NativeInput_cursor(JNIEnv* env, jclass, jfloatArray outState)
{
    float theState[5] = {0, 0, 0, 1, 1};
    {
        ActivityLock theLock;
        int w, h;
        SDL_Window* theWindow = FocusWindow(&w, &h);
        if (theWindow) {
            int thePixelWidth = w, thePixelHeight = h;
            SDL_GetWindowSizeInPixels(theWindow, &thePixelWidth, &thePixelHeight);
            float x = 0, y = 0;
            SDL_GetMouseState(&x, &y);
            theState[0] = x * (float)thePixelWidth / (float)(w > 0 ? w : 1);
            theState[1] = y * (float)thePixelHeight / (float)(h > 0 ? h : 1);
            theState[2] = SDL_GetWindowRelativeMouseMode(theWindow) ? 0.0f : 1.0f;
            theState[3] = (float)thePixelWidth;
            theState[4] = (float)thePixelHeight;
        }
    }
    int theChanges;
    {
        std::lock_guard<std::mutex> theLock(sCursorLock);
        if (!sCursorShown)
            theState[2] = 0.0f;
        theChanges = sCursorChanges;
    }
    env->SetFloatArrayRegion(outState, 0, 5, theState);
    return theChanges;
}

// NativeInput.cursorImage(int[] outInfo) -> the shape's pixels (null: the system arrow); outInfo = {width, height,
// hot x, hot y}
JNIEXPORT jintArray JNICALL Java_net_eenext_aoc_controls_NativeInput_cursorImage(JNIEnv* env, jclass, jintArray outInfo)
{
    std::lock_guard<std::mutex> theLock(sCursorLock);
    if (sCursor == NULL)
        return NULL;
    jint theInfo[4] = {sCursor->mWidth, sCursor->mHeight, sCursor->mHotX, sCursor->mHotY};
    env->SetIntArrayRegion(outInfo, 0, 4, theInfo);
    jintArray thePixels = env->NewIntArray((jsize)sCursor->mPixels.size());
    if (thePixels)
        env->SetIntArrayRegion(thePixels, 0, (jsize)sCursor->mPixels.size(),
                               reinterpret_cast<const jint*>(sCursor->mPixels.data()));
    return thePixels;
}

}   // extern "C"

#endif   // __ANDROID__
