package net.openee64.game;

import android.os.Bundle;
import android.view.ViewGroup;
import android.widget.FrameLayout;
import android.widget.RelativeLayout;

import net.openee64.game.controls.ControlOverlayView;
import net.openee64.game.controls.CursorView;
import net.openee64.game.controls.Editor;
import net.openee64.game.controls.NativeSink;

import org.libsdl.app.SDLActivity;

import java.io.File;

/** The game's activity: SDL's surface plus the touch-controls overlay on top of it. */
public class EEActivity extends SDLActivity {
    private ControlOverlayView overlay;
    private CursorView cursor;

    @Override
    protected String[] getLibraries() {
        return new String[]{"main"};   // SDL3 is linked into libmain.so
    }

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        // the controls and the editor's toolbar keep their own colours: a system dark mode (MIUI's "force dark")
        // recoloured them with the phone's theme
        if (android.os.Build.VERSION.SDK_INT >= 29) getWindow().getDecorView().setForceDarkAllowed(false);
        if (mLayout == null) return;
        FrameLayout root = new FrameLayout(this);
        overlay = new ControlOverlayView(this, new NativeSink(), new File(getFilesDir(), "controls-landscape.json"));
        root.addView(overlay, new FrameLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.MATCH_PARENT));
        new Editor(overlay).attach(root);
        // the pointer over everything, as a desktop's: drawn at the screen's rate, not the game's (never takes touches)
        cursor = new CursorView(this);
        root.addView(cursor, new FrameLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.MATCH_PARENT));
        mLayout.addView(root, new RelativeLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.MATCH_PARENT));
    }

    @Override
    protected void onPause() {
        if (overlay != null) {
            overlay.panicRelease();
            overlay.saveNow();
        }
        if (cursor != null) cursor.stop();
        super.onPause();
    }

    @Override
    protected void onResume() {
        super.onResume();
        if (cursor != null) cursor.start();
    }
}
