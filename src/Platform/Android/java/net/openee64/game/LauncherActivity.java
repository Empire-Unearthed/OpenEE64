package net.openee64.game;

import android.app.Activity;
import android.content.Intent;
import android.content.res.AssetManager;
import android.graphics.Color;
import android.os.Bundle;
import android.view.Gravity;
import android.view.WindowManager;
import android.widget.LinearLayout;
import android.widget.ProgressBar;
import android.widget.TextView;

import java.io.BufferedInputStream;
import java.io.BufferedReader;
import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.InputStreamReader;
import java.io.OutputStream;
import java.util.zip.ZipEntry;
import java.util.zip.ZipInputStream;

/**
 * The launcher: on the first run (or after an update that changed the data) it unpacks the game's data from the APK
 * (assets/data.zip) into the app's external files folder, which the native side uses as the data root, then starts
 * the game. Saved games and settings already there are never deleted.
 */
public class LauncherActivity extends Activity {
    private TextView status;
    private ProgressBar bar;
    private volatile boolean destroyed;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        LinearLayout col = new LinearLayout(this);
        col.setOrientation(LinearLayout.VERTICAL);
        col.setGravity(Gravity.CENTER);
        col.setBackgroundColor(Color.BLACK);
        if (android.os.Build.VERSION.SDK_INT >= 29) getWindow().getDecorView().setForceDarkAllowed(false);
        int pad = (int) (32 * getResources().getDisplayMetrics().density);
        col.setPadding(pad, pad, pad, pad);
        status = new TextView(this);
        status.setTextColor(Color.WHITE);
        status.setGravity(Gravity.CENTER);
        status.setText("Empire Earth");
        col.addView(status);
        bar = new ProgressBar(this, null, android.R.attr.progressBarStyleHorizontal);
        bar.setMax(1000);
        col.addView(bar, new LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT,
                LinearLayout.LayoutParams.WRAP_CONTENT));
        setContentView(col);

        final File root = getExternalFilesDir(null);
        if (root == null) {
            status.setText("No external storage available for the game data.");
            return;
        }
        new Thread(new Runnable() {
            @Override public void run() { prepare(root); }
        }, "data-unpack").start();
    }

    @Override
    protected void onDestroy() {
        destroyed = true;
        super.onDestroy();
    }

    private String readAsset(String name) {
        try (InputStream in = getAssets().open(name);
             BufferedReader r = new BufferedReader(new InputStreamReader(in, "UTF-8"))) {
            String s = r.readLine();
            return s == null ? "" : s.trim();
        } catch (IOException e) {
            return null;
        }
    }

    private void ui(final String text, final int progress) {
        runOnUiThread(new Runnable() {
            @Override public void run() {
                if (text != null) status.setText(text);
                if (progress >= 0) bar.setProgress(progress);
            }
        });
    }

    private void prepare(File root) {
        String version = readAsset("data.version");
        File marker = new File(root, ".data-version");
        if (version != null) {
            String have = null;
            if (marker.isFile()) {
                try (BufferedReader r = new BufferedReader(new java.io.FileReader(marker))) { have = r.readLine(); }
                catch (IOException ignored) { }
            }
            if (!version.equals(have)) {
                long total = 0;
                String sizeText = readAsset("data.size");
                try { total = Long.parseLong(sizeText == null ? "0" : sizeText); } catch (NumberFormatException ignored) { }
                if (root.getUsableSpace() < total + (64L << 20)) {
                    ui("Not enough free space: the game data needs " + (total >> 20) + " MB.", 0);
                    return;
                }
                try {
                    unpack(root, total);
                    copyConfigIfMissing(root);
                    new File(root, "Data/Saved Games").mkdirs();
                    try (FileOutputStream out = new FileOutputStream(marker)) { out.write(version.getBytes("UTF-8")); }
                } catch (IOException e) {
                    ui("Unpacking the game data failed: " + e.getMessage(), -1);
                    return;
                }
            }
        }
        else if (!setupDoneBefore(root)) {
            // an APK without the game's data: the setup makes it from the player's setup program (Setup.java)
            runOnUiThread(new Runnable() {
                @Override public void run() { setupOrPick(); }
            });
            return;
        }
        startGame();
    }

    private void startGame() {
        if (destroyed) return;
        runOnUiThread(new Runnable() {
            @Override public void run() {
                startActivity(new Intent(LauncherActivity.this, EEActivity.class));
                finish();
            }
        });
    }

    private void unpack(File root, long total) throws IOException {
        ui("Unpacking game data (first run only)...", 0);
        String rootPath = root.getCanonicalPath() + File.separator;
        long done = 0;
        byte[] buf = new byte[1 << 16];
        try (InputStream raw = getAssets().open("data.zip", AssetManager.ACCESS_STREAMING);
             ZipInputStream zin = new ZipInputStream(new BufferedInputStream(raw, 1 << 20))) {
            ZipEntry e;
            int lastShown = -1;
            while ((e = zin.getNextEntry()) != null) {
                File out = new File(root, e.getName());
                if (!out.getCanonicalPath().startsWith(rootPath)) continue;   // never write outside the data root
                if (e.isDirectory()) { out.mkdirs(); continue; }
                // the player's own files (Users: civilizations) win over the seeds an update brings
                if (e.getName().startsWith("Users/") && out.exists()) continue;
                File dir = out.getParentFile();
                if (dir != null) dir.mkdirs();
                try (OutputStream os = new FileOutputStream(out)) {
                    for (int n; (n = zin.read(buf)) > 0; ) { os.write(buf, 0, n); done += n; }
                }
                int shown = total > 0 ? (int) Math.min(1000, done * 1000 / total) : 0;
                if (shown != lastShown) {
                    lastShown = shown;
                    ui("Unpacking game data (first run only)... " + shown / 10 + "%", shown);
                }
            }
        }
    }

    // ---- the setup on the phone (an APK without the game's data) ----

    private static final int PICK_SETUP = 1;
    private static final String SETUP_EXE = "EE_Setup.exe";   // (the name a picked file is copied to)
    private static final String DOWNLOAD_PAGE = "https://empireearth.eu/download/";

    /** The setup program in the data root: one copied there with adb, or one picked earlier. */
    private File findSetupExe(File root) {
        File named = new File(root, SETUP_EXE);
        if (named.isFile()) return named;
        File[] files = root.listFiles();
        if (files != null)
            for (File f : files)
                if (f.isFile() && f.getName().toLowerCase(java.util.Locale.ROOT).endsWith(".exe")) return f;
        return null;
    }

    private boolean setupRunning() {
        android.app.ActivityManager am = (android.app.ActivityManager) getSystemService(ACTIVITY_SERVICE);
        java.util.List<android.app.ActivityManager.RunningAppProcessInfo> procs = am.getRunningAppProcesses();
        if (procs != null)
            for (android.app.ActivityManager.RunningAppProcessInfo p : procs)
                if (p.processName.endsWith(":setup")) return true;
        return false;
    }

    private void setupOrPick() {
        File root = getExternalFilesDir(null);
        if (setupRunning()) { watchSetup(root, true); return; }   // (the launcher came back during a setup)
        File exe = findSetupExe(root);
        if (exe != null) { startSetup(root, exe); return; }
        status.setText("Empire Earth is set up from the Empire Earth Community's setup program, as on a computer. "
                + "Download \"Empire Earth: Vanilla\" (EE_Setup.exe) from\n" + DOWNLOAD_PAGE
                + "\n\nthen choose the file, or copy it with adb to\n" + root.getPath() + "\nand open the app again.");
        // (only the download page is a link: the folder's name would be taken for a web address too)
        android.text.util.Linkify.addLinks(status, java.util.regex.Pattern.compile(java.util.regex.Pattern.quote(DOWNLOAD_PAGE)), null);
        bar.setVisibility(android.view.View.GONE);
        showButton("Choose the setup program", new Runnable() {
            @Override public void run() {
                Intent pick = new Intent(Intent.ACTION_OPEN_DOCUMENT);
                pick.addCategory(Intent.CATEGORY_OPENABLE);
                pick.setType("*/*");
                startActivityForResult(pick, PICK_SETUP);
            }
        });
    }

    private android.widget.Button button;

    private void showButton(String text, final Runnable action) {
        if (button == null) {
            button = new android.widget.Button(this);
            button.setTextColor(Color.WHITE);   // (its own colours: a system dark mode left white text on grey)
            button.setBackgroundColor(0xFF2A2A2A);
            ((LinearLayout) status.getParent()).addView(button);
        }
        button.setText(text);
        button.setVisibility(action == null ? android.view.View.GONE : android.view.View.VISIBLE);
        button.setOnClickListener(action == null ? null : new android.view.View.OnClickListener() {
            @Override public void onClick(android.view.View v) { action.run(); }
        });
    }

    @Override
    protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        super.onActivityResult(requestCode, resultCode, data);
        if (requestCode != PICK_SETUP || resultCode != RESULT_OK || data == null || data.getData() == null) return;
        final android.net.Uri uri = data.getData();
        final File root = getExternalFilesDir(null);
        showButton(null, null);
        bar.setVisibility(android.view.View.VISIBLE);
        new Thread(new Runnable() {
            @Override public void run() {
                File exe = new File(root, SETUP_EXE);
                File part = new File(root, SETUP_EXE + ".part");
                long total = -1;
                try (android.database.Cursor c = getContentResolver().query(uri, null, null, null, null)) {
                    int col = c == null ? -1 : c.getColumnIndex(android.provider.OpenableColumns.SIZE);
                    if (col >= 0 && c.moveToFirst() && !c.isNull(col)) total = c.getLong(col);
                } catch (RuntimeException ignored) { }
                try (InputStream in = getContentResolver().openInputStream(uri);
                     OutputStream out = new FileOutputStream(part)) {
                    byte[] buf = new byte[1 << 20];
                    long done = 0;
                    int lastShown = -1;
                    for (int n; (n = in.read(buf)) > 0; ) {
                        out.write(buf, 0, n);
                        done += n;
                        int shown = total > 0 ? (int) Math.min(1000, done * 1000 / total) : 0;
                        if (shown != lastShown) {
                            lastShown = shown;
                            ui("Copying the setup program... " + (done >> 20) + " MB", shown);
                        }
                    }
                } catch (IOException | RuntimeException e) {
                    part.delete();
                    ui("Copying the setup program failed: " + e.getMessage(), 0);
                    runOnUiThread(new Runnable() { @Override public void run() { setupOrPick(); } });
                    return;
                }
                part.renameTo(exe);
                runOnUiThread(new Runnable() { @Override public void run() { startSetup(root, exe); } });
            }
        }, "setup-copy").start();
    }

    private void startSetup(File root, File exe) {
        new File(root, Setup.STATUS).delete();
        Intent i = new Intent(this, Setup.class).putExtra(Setup.EXTRA_EXE, exe.getPath());
        if (android.os.Build.VERSION.SDK_INT >= 26) startForegroundService(i); else startService(i);
        watchSetup(root, false);
    }

    /** Shows the setup's progress (its status file) until it ends; the game starts when it went well. */
    private void watchSetup(final File root, final boolean resumed) {
        showButton(null, null);
        bar.setVisibility(android.view.View.VISIBLE);
        status.setText("Setting up Empire Earth...");
        final android.os.Handler h = new android.os.Handler(android.os.Looper.getMainLooper());
        final long since = android.os.SystemClock.uptimeMillis();
        h.post(new Runnable() {
            @Override public void run() {
                if (destroyed) return;
                org.json.JSONObject st = null;
                String text = Setup.readAll(new File(root, Setup.STATUS));
                if (text != null) {
                    try { st = new org.json.JSONObject(text); } catch (org.json.JSONException ignored) { }
                }
                Object result = st == null ? null : st.opt("result");
                boolean running = setupRunning();
                if (result instanceof String) {
                    if ("ok".equals(result)) { setupDone(root); return; }
                    setupFailed(root, (String) result);
                    return;
                }
                if (!running && android.os.SystemClock.uptimeMillis() - since > 4000) {
                    setupFailed(root, "the setup stopped before it ended (the phone's log, tag EE, says why)");
                    return;
                }
                if (st != null) {
                    int done = st.optInt("done"), total = Math.max(1, st.optInt("total", 1));
                    status.setText("Setting up Empire Earth (" + done + " of " + total + "): " + st.optString("step")
                            + "\n" + st.optString("detail") + "\n" + st.optString("line"));
                    bar.setProgress(Math.min(1000, Math.max(0, (done - 1) * 1000 / total)));
                }
                h.postDelayed(this, 300);
            }
        });
    }

    /** The game was set up here: the setup's mark, or the installer's record (written only when an install ended
     *  well; the setup's process may be gone before it writes its mark). */
    private static boolean setupDoneBefore(File root) {
        return new File(root, Setup.DONE).isFile() || new File(root, "install.json").isFile();
    }

    private void setupDone(File root) {
        try { new FileOutputStream(new File(root, Setup.DONE)).close(); } catch (IOException ignored) { }
        // the setup program is no longer needed (the setup made the game's data from it): its room goes back
        File exe = findSetupExe(root);
        if (exe != null) exe.delete();
        try { copyConfigIfMissing(root); } catch (IOException ignored) { }
        new File(root, "Data/Saved Games").mkdirs();
        startGame();
    }

    private void setupFailed(final File root, String why) {
        status.setText("The setup failed: " + why);
        bar.setVisibility(android.view.View.GONE);
        showButton("Try again", new Runnable() {
            @Override public void run() {
                File exe = findSetupExe(root);
                if (exe != null) startSetup(root, exe); else setupOrPick();
            }
        });
    }

    private void copyConfigIfMissing(File root) throws IOException {
        File cfg = new File(root, "config.yaml");
        if (cfg.exists()) return;   // the player's own settings win
        try (InputStream in = getAssets().open("config.yaml"); OutputStream out = new FileOutputStream(cfg)) {
            byte[] buf = new byte[4096];
            for (int n; (n = in.read(buf)) > 0; ) out.write(buf, 0, n);
        } catch (IOException e) {
            // no bundled config: the game writes its defaults
        }
    }
}
