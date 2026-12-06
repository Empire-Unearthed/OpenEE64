// Android glue (compiled for android-arm64 only): the entry SDLActivity calls, the platform's pointer calls, and the
// pointer's state and typed text for the Java touch-controls overlay. The overlay's mouse and keys go through SDLActivity's
// own entry points (onNativeMouse, onNativeKeyDown), so PlatWindow.cpp translates them exactly like a desktop's.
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
#include <unwind.h>
#include <pthread.h>
#include <stdio.h>
#include <unistd.h>

#include "platform/PlatPath.h"
#include "platform/PlatWindow.h"

extern "C" int main(int argc, char** argv);

// SDL's internal C entry points the overlay's JNI calls use: SDL_SendKeyboardText (SDL's Java side has no entry for
// text: SDLInputConnection is package-private) and the activity lock the cursor's window query takes, as SDL's own
// Android code does (SDL is linked in statically)
extern "C" {
void SDL_SendKeyboardText(const char* text);
void Android_LockActivityMutex(void);
void Android_UnlockActivityMutex(void);
}

namespace {

// bionic has no backtrace() before API 33; the unwinder the NDK links in walks the stack instead
struct UnwindState {
    void** mFrames;
    int mCount, mMax, mSkip;
};

_Unwind_Reason_Code UnwindFrame(struct _Unwind_Context* inContext, void* inState)
{
    UnwindState* theState = static_cast<UnwindState*>(inState);
    uintptr_t thePC = _Unwind_GetIP(inContext);
    if (thePC != 0) {
        if (theState->mSkip > 0)
            theState->mSkip--;
        else if (theState->mCount < theState->mMax)
            theState->mFrames[theState->mCount++] = reinterpret_cast<void*>(thePC);
    }
    return theState->mCount < theState->mMax ? _URC_NO_REASON : _URC_END_OF_STACK;
}

// stdout and stderr go nowhere in an app: a thread copies them to the log, line by line (tag "EE"). Rust's panic
// messages (wgpu-native) and the game's own reports arrive there
void* CopyOutputToLog(void* inPipe)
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

void RedirectOutputToLog()
{
    int thePipe[2];
    if (pipe(thePipe) != 0)
        return;
    setvbuf(stdout, NULL, _IOLBF, 0);
    setvbuf(stderr, NULL, _IONBF, 0);
    dup2(thePipe[1], STDOUT_FILENO);
    dup2(thePipe[1], STDERR_FILENO);
    pthread_t theThread;
    if (pthread_create(&theThread, NULL, CopyOutputToLog, (void*)(intptr_t)thePipe[0]) == 0)
        pthread_detach(theThread);
}

}   // namespace

extern "C" int PlatStackCapture(void** outFrames, int inMax)
{
    UnwindState theState = {outFrames, 0, inMax, 1};   // (its own frame left out)
    _Unwind_Backtrace(UnwindFrame, &theState);
    return theState.mCount;
}

// SDLActivity loads libmain.so and calls this by name (SDL_main). The game's own main stays unchanged.
extern "C" __attribute__((visibility("default"))) int SDL_main(int argc, char** argv)
{
    RedirectOutputToLog();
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

}   // namespace

extern "C" {

JNIEXPORT void JNICALL Java_net_openee64_game_controls_NativeInput_text(JNIEnv* env, jclass, jstring inText)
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

// NativeInput.cursor(float[] out) -> the count of shape changes; out = {x, y, shown, width in pixels, height in pixels,
// the game holds the pointer, window width, window height}: the position and the sizes in window pixels. Not shown while
// the game holds the pointer (relative mode) or has no window
JNIEXPORT jint JNICALL Java_net_openee64_game_controls_NativeInput_cursor(JNIEnv* env, jclass, jfloatArray outState)
{
    float theState[8] = {0, 0, 0, 1, 1, 0, 0, 0};
    {
        ActivityLock theLock;
        int w, h;
        SDL_Window* theWindow = FocusWindow(&w, &h);
        if (theWindow) {
            int thePixelWidth = w, thePixelHeight = h;
            SDL_GetWindowSizeInPixels(theWindow, &thePixelWidth, &thePixelHeight);
            float x = 0, y = 0;
            SDL_GetMouseState(&x, &y);
            bool theRelative = SDL_GetWindowRelativeMouseMode(theWindow);
            theState[0] = x * (float)thePixelWidth / (float)(w > 0 ? w : 1);
            theState[1] = y * (float)thePixelHeight / (float)(h > 0 ? h : 1);
            theState[2] = theRelative ? 0.0f : 1.0f;
            theState[3] = (float)thePixelWidth;
            theState[4] = (float)thePixelHeight;
            theState[5] = theRelative ? 1.0f : 0.0f;
            theState[6] = (float)w;
            theState[7] = (float)h;
        }
    }
    int theChanges;
    {
        std::lock_guard<std::mutex> theLock(sCursorLock);
        if (!sCursorShown)
            theState[2] = 0.0f;
        theChanges = sCursorChanges;
    }
    env->SetFloatArrayRegion(outState, 0, 8, theState);
    return theChanges;
}

// NativeInput.cursorImage(int[] outInfo) -> the shape's pixels (null: the system arrow); outInfo = {width, height,
// hot x, hot y}
JNIEXPORT jintArray JNICALL Java_net_openee64_game_controls_NativeInput_cursorImage(JNIEnv* env, jclass, jintArray outInfo)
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
