package net.openee64.game.controls;

import android.content.Context;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.Rect;
import android.graphics.RectF;
import android.view.Choreographer;
import android.view.View;

/**
 * The game's pointer, drawn over the game and the controls at the screen's own refresh rate: Android shows no system
 * pointer without a physical mouse, so the game's system-pointer calls (src/Platform/SDL/PlatAndroid.cpp) land here,
 * as they become the window system's cursor on a desktop. Each frame it reads the pointer's position and redraws only
 * when the position, visibility or shape changed; it never takes touches.
 */
public class CursorView extends View implements Choreographer.FrameCallback {
    private final float[] state = new float[8];
    private final int[] info = new int[4];
    private final Paint paint = new Paint(Paint.FILTER_BITMAP_FLAG);
    private final Paint arrowFill = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint arrowEdge = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Path arrow = new Path();
    private final Rect src = new Rect();
    private final RectF dst = new RectF();
    private Bitmap bitmap;      // null: the system arrow
    private int hotX, hotY;
    private int changes = -1;
    private float x = -1, y = -1, scale = 1f;
    private boolean shown;
    private boolean running;

    public CursorView(Context context) {
        super(context);
        setClickable(false);
        setFocusable(false);
        if (android.os.Build.VERSION.SDK_INT >= 29) setForceDarkAllowed(false);   // (its own colours, as the controls)
        float d = context.getResources().getDisplayMetrics().density;
        // the system arrow (the lobby's pointer, as a desktop shows its own there)
        arrow.moveTo(0, 0);
        arrow.lineTo(0, 17 * d);
        arrow.lineTo(4.5f * d, 12.8f * d);
        arrow.lineTo(7.6f * d, 19.5f * d);
        arrow.lineTo(10.4f * d, 18.2f * d);
        arrow.lineTo(7.4f * d, 11.6f * d);
        arrow.lineTo(13 * d, 11.6f * d);
        arrow.close();
        arrowFill.setColor(0xFFFFFFFF);
        arrowEdge.setColor(0xFF000000);
        arrowEdge.setStyle(Paint.Style.STROKE);
        arrowEdge.setStrokeWidth(1.2f * d);
        arrowEdge.setStrokeJoin(Paint.Join.ROUND);
    }

    @Override
    protected void onAttachedToWindow() {
        super.onAttachedToWindow();
        start();
    }

    @Override
    protected void onDetachedFromWindow() {
        stop();
        super.onDetachedFromWindow();
    }

    public void start() {
        if (running) return;
        running = true;
        Choreographer.getInstance().postFrameCallback(this);
    }

    public void stop() {
        running = false;
        Choreographer.getInstance().removeFrameCallback(this);
    }

    @Override
    public void doFrame(long frameTimeNanos) {
        if (!running) return;
        Choreographer.getInstance().postFrameCallback(this);
        int now;
        try {
            now = NativeInput.cursor(state);
        } catch (UnsatisfiedLinkError e) {
            return;   // the game library is not loaded yet
        }
        boolean dirty = false;
        if (now != changes) {
            changes = now;
            int[] pixels = NativeInput.cursorImage(info);
            if (bitmap != null) { bitmap.recycle(); bitmap = null; }
            if (pixels != null && info[0] > 0 && info[1] > 0 && pixels.length >= info[0] * info[1]) {
                bitmap = Bitmap.createBitmap(pixels, info[0], info[1], Bitmap.Config.ARGB_8888);
                hotX = info[2];
                hotY = info[3];
            }
            dirty = true;
        }
        float s = state[3] > 0 ? getWidth() / state[3] : 1f;   // window pixels -> this view's
        boolean nowShown = state[2] != 0f;
        if (state[0] != x || state[1] != y || nowShown != shown || s != scale) dirty = true;
        x = state[0];
        y = state[1];
        shown = nowShown;
        scale = s;
        if (dirty) invalidate();
    }

    @Override
    protected void onDraw(Canvas canvas) {
        if (!shown || x < 0 || y < 0) return;
        float px = x * scale, py = y * scale;
        if (bitmap != null) {
            src.set(0, 0, bitmap.getWidth(), bitmap.getHeight());
            dst.set(px - hotX * scale, py - hotY * scale, px + (bitmap.getWidth() - hotX) * scale,
                    py + (bitmap.getHeight() - hotY) * scale);
            canvas.drawBitmap(bitmap, src, dst, paint);
        } else {
            canvas.save();
            canvas.translate(px, py);
            canvas.drawPath(arrow, arrowFill);
            canvas.drawPath(arrow, arrowEdge);
            canvas.restore();
        }
    }
}
