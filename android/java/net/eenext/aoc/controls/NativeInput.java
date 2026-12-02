package net.eenext.aoc.controls;

/** JNI entry points of the game library (src/Platform/SDL/PlatAndroid.cpp). */
public final class NativeInput {
    private NativeInput() {}

    public static native void key(String sdlName, boolean down);

    public static native void button(int sdlButton, boolean down);

    public static native void move(float dx, float dy);

    public static native void wheel(float delta);

    public static native void text(String text);

    /** The pointer: returns the count of shape changes; out = {x, y, shown (0/1), window width, window height}. */
    public static native int cursor(float[] out);

    /** The pointer's picture (0xAARRGGBB), null for the system arrow; info = {width, height, hot x, hot y}. */
    public static native int[] cursorImage(int[] info);
}
