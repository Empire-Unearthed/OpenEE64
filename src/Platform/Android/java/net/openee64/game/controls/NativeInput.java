package net.openee64.game.controls;

import android.view.KeyEvent;
import android.view.MotionEvent;

import org.libsdl.app.SDLActivity;

import java.util.HashMap;

/**
 * The overlay's input to the game, through the entry points SDL's own activity gives (SDLActivity.onNativeMouse,
 * onNativeKeyDown and onNativeKeyUp): they take SDL's activity lock themselves and keep the mouse and keyboard state
 * the game polls. The natives of the game library (src/Platform/Android/PlatAndroid.cpp) are the pointer's picture and
 * state, and typed text.
 */
public final class NativeInput {
    private NativeInput() {}

    /**
     * Pointer pixels for each pixel of finger motion at the original's default Mouse Sensitivity: (0.3125 + 1/16) * 4
     * (RTSMouse::Update's raw-motion formula, with the bounds equal to the desktop). A player's own speed is the
     * controls' Cursor sensitivity.
     */
    private static final float POINTER_SPEED = 1.5f;

    /** SDL scancode names to Android key codes (SDL's own table turns them back: SDL_androidkeyboard.c). */
    private static final HashMap<String, Integer> KEYS = new HashMap<>();

    static {
        for (char c = 'A'; c <= 'Z'; c++) KEYS.put(String.valueOf(c), KeyEvent.KEYCODE_A + (c - 'A'));
        for (char c = '0'; c <= '9'; c++) KEYS.put(String.valueOf(c), KeyEvent.KEYCODE_0 + (c - '0'));
        for (int i = 1; i <= 12; i++) KEYS.put("F" + i, KeyEvent.KEYCODE_F1 + (i - 1));
        for (int i = 0; i <= 9; i++) KEYS.put("Keypad " + i, KeyEvent.KEYCODE_NUMPAD_0 + i);
        KEYS.put("Up", KeyEvent.KEYCODE_DPAD_UP);
        KEYS.put("Down", KeyEvent.KEYCODE_DPAD_DOWN);
        KEYS.put("Left", KeyEvent.KEYCODE_DPAD_LEFT);
        KEYS.put("Right", KeyEvent.KEYCODE_DPAD_RIGHT);
        KEYS.put("Space", KeyEvent.KEYCODE_SPACE);
        KEYS.put("Return", KeyEvent.KEYCODE_ENTER);
        KEYS.put("Escape", KeyEvent.KEYCODE_ESCAPE);
        KEYS.put("Tab", KeyEvent.KEYCODE_TAB);
        KEYS.put("Backspace", KeyEvent.KEYCODE_DEL);
        KEYS.put("Delete", KeyEvent.KEYCODE_FORWARD_DEL);
        KEYS.put("Insert", KeyEvent.KEYCODE_INSERT);
        KEYS.put("Home", KeyEvent.KEYCODE_MOVE_HOME);
        KEYS.put("End", KeyEvent.KEYCODE_MOVE_END);
        KEYS.put("PageUp", KeyEvent.KEYCODE_PAGE_UP);
        KEYS.put("PageDown", KeyEvent.KEYCODE_PAGE_DOWN);
        KEYS.put("Left Ctrl", KeyEvent.KEYCODE_CTRL_LEFT);
        KEYS.put("Left Shift", KeyEvent.KEYCODE_SHIFT_LEFT);
        KEYS.put("Left Alt", KeyEvent.KEYCODE_ALT_LEFT);
        KEYS.put("Right Ctrl", KeyEvent.KEYCODE_CTRL_RIGHT);
        KEYS.put("Right Shift", KeyEvent.KEYCODE_SHIFT_RIGHT);
        KEYS.put("Right Alt", KeyEvent.KEYCODE_ALT_RIGHT);
        KEYS.put("Left GUI", KeyEvent.KEYCODE_META_LEFT);
        KEYS.put("Menu", KeyEvent.KEYCODE_MENU);
        KEYS.put("CapsLock", KeyEvent.KEYCODE_CAPS_LOCK);
        KEYS.put("NumLockClear", KeyEvent.KEYCODE_NUM_LOCK);
        KEYS.put("ScrollLock", KeyEvent.KEYCODE_SCROLL_LOCK);
        KEYS.put(",", KeyEvent.KEYCODE_COMMA);
        KEYS.put(".", KeyEvent.KEYCODE_PERIOD);
        KEYS.put("/", KeyEvent.KEYCODE_SLASH);
        KEYS.put(";", KeyEvent.KEYCODE_SEMICOLON);
        KEYS.put("'", KeyEvent.KEYCODE_APOSTROPHE);
        KEYS.put("[", KeyEvent.KEYCODE_LEFT_BRACKET);
        KEYS.put("]", KeyEvent.KEYCODE_RIGHT_BRACKET);
        KEYS.put("\\", KeyEvent.KEYCODE_BACKSLASH);
        KEYS.put("-", KeyEvent.KEYCODE_MINUS);
        KEYS.put("=", KeyEvent.KEYCODE_EQUALS);
        KEYS.put("`", KeyEvent.KEYCODE_GRAVE);
        KEYS.put("Keypad +", KeyEvent.KEYCODE_NUMPAD_ADD);
        KEYS.put("Keypad -", KeyEvent.KEYCODE_NUMPAD_SUBTRACT);
        KEYS.put("Keypad *", KeyEvent.KEYCODE_NUMPAD_MULTIPLY);
        KEYS.put("Keypad /", KeyEvent.KEYCODE_NUMPAD_DIVIDE);
        KEYS.put("Keypad .", KeyEvent.KEYCODE_NUMPAD_DOT);
        KEYS.put("Keypad Enter", KeyEvent.KEYCODE_NUMPAD_ENTER);
        KEYS.put("Pause", KeyEvent.KEYCODE_BREAK);
        KEYS.put("PrintScreen", KeyEvent.KEYCODE_SYSRQ);
    }

    // the pointer in window pixels, kept here: the game reads it as an absolute position (ISMouse::GetPointer)
    private static float cursorX = -1f;   // negative: not placed yet, the first use puts it at the window's centre
    private static float cursorY = -1f;
    private static float restX, restY;    // the fractions of a held pointer's motion (the game reads whole pixels)
    private static int heldButtons;       // MotionEvent.BUTTON_* of the buttons held, as SDL's onNativeMouse takes them
    private static final float[] window = new float[8];

    /** A key by its SDL scancode name ("A", "Left Ctrl", "Return", "F5", "Up" ...); a name with no Android key is ignored. */
    public static void key(String sdlName, boolean down) {
        Integer code = KEYS.get(sdlName);
        if (code == null) return;
        if (down) SDLActivity.onNativeKeyDown(code); else SDLActivity.onNativeKeyUp(code);
    }

    /** button: 1 left, 2 middle, 3 right. */
    public static synchronized void button(int sdlButton, boolean down) {
        if (!queryWindow(true)) return;
        int bit = sdlButton == 3 ? MotionEvent.BUTTON_SECONDARY
                : sdlButton == 2 ? MotionEvent.BUTTON_TERTIARY : MotionEvent.BUTTON_PRIMARY;
        int held = down ? (heldButtons | bit) : (heldButtons & ~bit);
        if (held == heldButtons) return;
        placeCursor();
        heldButtons = held;
        // in relative mode (the game holds the pointer) a position would read as a jump: no motion
        boolean relative = window[5] != 0f;
        SDLActivity.onNativeMouse(held, down ? MotionEvent.ACTION_DOWN : MotionEvent.ACTION_UP,
                relative ? 0f : cursorX, relative ? 0f : cursorY, relative);
    }

    /** Relative motion of the pointer (finger pixels); inside the window. */
    public static synchronized void move(float dx, float dy) {
        if (!queryWindow(false)) return;
        placeCursor();
        if (window[5] != 0f) {
            // the game holds the pointer (free look, grab scroll): the raw motion in whole pixels, the pointer stays put
            restX += dx;
            restY += dy;
            int stepX = (int) restX, stepY = (int) restY;
            restX -= stepX;
            restY -= stepY;
            if (stepX != 0 || stepY != 0)
                SDLActivity.onNativeMouse(heldButtons, MotionEvent.ACTION_MOVE, stepX, stepY, true);
            return;
        }
        float w = window[6], h = window[7];
        cursorX = Math.max(0f, Math.min(w - 1f, cursorX + dx * POINTER_SPEED));
        cursorY = Math.max(0f, Math.min(h - 1f, cursorY + dy * POINTER_SPEED));
        SDLActivity.onNativeMouse(heldButtons, MotionEvent.ACTION_MOVE, cursorX, cursorY, false);
    }

    /** One wheel notch: +1 up (zoom in), -1 down. */
    public static synchronized void wheel(float delta) {
        if (!queryWindow(false)) return;
        SDLActivity.onNativeMouse(heldButtons, MotionEvent.ACTION_SCROLL, 0f, delta, false);
    }

    /** Window state older than this (nanoseconds) is read again: about one frame at 120 Hz. */
    private static final long WINDOW_MAX_AGE = 8_000_000L;
    private static long windowRead;

    /**
     * Reads the window's size and whether the game holds the pointer. The size changes rarely and the holding at
     * most once a frame, so moves and wheel notches reuse a read up to WINDOW_MAX_AGE old instead of a JNI call
     * (and SDL's activity lock) for every touch event, which comes in at 100 to 240 a second. A button always reads.
     */
    private static boolean queryWindow(boolean fresh) {
        long now = System.nanoTime();
        if (fresh || now - windowRead > WINDOW_MAX_AGE || window[6] < 1f) {
            cursor(window);
            windowRead = now;
        }
        return window[6] >= 1f && window[7] >= 1f;   // no window yet: nothing to send to
    }

    private static void placeCursor() {
        if (cursorX < 0f) {   // where a player expects the pointer: the middle, not the corner
            cursorX = window[6] * 0.5f;
            cursorY = window[7] * 0.5f;
        }
    }

    /**
     * Text typed by the overlay's own keyboard. SDL's Java side has no entry for text (SDLInputConnection is
     * package-private), so this is the one input call that goes to SDL's C function; the game's own text fields get the
     * system keyboard through SDL_StartTextInput.
     */
    public static native void text(String text);

    /**
     * The pointer: returns the count of shape changes; out = {x, y, shown (0/1), width in pixels, height in pixels,
     * the game holds the pointer (0/1), window width, window height} (the position and the sizes in window pixels).
     */
    public static native int cursor(float[] out);

    /** The pointer's picture (0xAARRGGBB), null for the system arrow; info = {width, height, hot x, hot y}. */
    public static native int[] cursorImage(int[] info);
}
