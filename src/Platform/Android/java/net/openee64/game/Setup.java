package net.openee64.game;

import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.Service;
import android.content.Context;
import android.content.Intent;
import android.content.pm.ServiceInfo;
import android.os.Build;
import android.os.IBinder;
import android.os.Process;
import android.util.Log;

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
 * The game's setup on the phone: the installer (android/setup/android_setup.py) run by an embedded Python
 * (libeesetup.so) on the player's Empire Earth setup program, as the desktop installers run it. It runs in its own
 * process (":setup", AndroidManifest.xml), which ends as soon as the setup does: Python is never alive beside the
 * game, and nothing of it stays in memory. The launcher reads the progress from STATUS (JSON, android_setup.py).
 */
public class Setup extends Service {
    static final String EXTRA_EXE = "exe";
    static final String STATUS = "setup-status.json";
    static final String DONE = ".setup-done";
    private static final String TAG = "EE";
    private static final String CHANNEL = "setup";

    // (android/native/eesetup.c) argv[0] is the script
    private static native int run(String pythonHome, String[] argv);

    private boolean started;

    @Override public IBinder onBind(Intent intent) { return null; }

    @Override
    public int onStartCommand(Intent intent, int flags, int startId) {
        foreground();
        if (started || intent == null) return START_NOT_STICKY;   // (one setup per process)
        started = true;
        final String exe = intent.getStringExtra(EXTRA_EXE);
        new Thread(new Runnable() {
            @Override public void run() { setup(exe); }
        }, "setup").start();
        return START_NOT_STICKY;
    }

    private void foreground() {
        // (a foreground service: the setup takes minutes and goes on while the player is in another app)
        NotificationManager nm = (NotificationManager) getSystemService(Context.NOTIFICATION_SERVICE);
        Notification.Builder b;
        if (Build.VERSION.SDK_INT >= 26) {
            nm.createNotificationChannel(new NotificationChannel(CHANNEL, "Setup", NotificationManager.IMPORTANCE_LOW));
            b = new Notification.Builder(this, CHANNEL);
        } else {
            b = new Notification.Builder(this);
        }
        Notification n = b.setContentTitle("OpenEE64").setContentText("Setting up the game...")
                .setSmallIcon(android.R.drawable.stat_sys_download).setOngoing(true).build();
        if (Build.VERSION.SDK_INT >= 29)
            startForeground(1, n, ServiceInfo.FOREGROUND_SERVICE_TYPE_DATA_SYNC);
        else
            startForeground(1, n);
    }

    private void setup(String exe) {
        File root = getExternalFilesDir(null);
        File status = new File(root, STATUS);
        int result;
        try {
            // Python and the installer's kit go to the internal files folder: the kit's unpacker (libeeblast.so)
            // and Python's own modules are loaded from there, and the shared storage cannot hold a library
            File home = new File(getFilesDir(), "python");
            File setupDir = new File(getFilesDir(), "setup");
            unpackOnce("python.zip", home);
            unpackOnce("setup.zip", setupDir);
            System.loadLibrary("python3.14");
            System.loadLibrary("eesetup");
            result = run(home.getPath(), new String[] {
                    new File(setupDir, "android_setup.py").getPath(), new File(setupDir, "kit").getPath(),
                    exe, root.getPath(), status.getPath() });
        } catch (Throwable e) {
            Log.e(TAG, "setup failed to start", e);
            writeFailure(status, "the setup did not start: " + e);
            result = 1;
        }
        Log.i(TAG, "setup ended: " + result);
        if (result == 0) {
            try { new FileOutputStream(new File(root, DONE)).close(); } catch (IOException ignored) { }
        }
        // the process ends with the setup: the interpreter, its modules and its memory go with it
        stopForeground(true);
        stopSelf();
        Process.killProcess(Process.myPid());
    }

    /** Unpacks an APK asset (a zip) into dir, unless this APK's copy is already there. */
    private void unpackOnce(String asset, File dir) throws IOException {
        String stamp = String.valueOf(new File(getApplicationInfo().sourceDir).lastModified());   // (this APK)
        File marker = new File(dir, ".from-apk");
        if (marker.isFile() && stamp.equals(readLine(marker))) return;
        deleteTree(dir);
        dir.mkdirs();
        String dirPath = dir.getCanonicalPath() + File.separator;
        byte[] buf = new byte[1 << 16];
        try (InputStream raw = getAssets().open(asset);
             ZipInputStream zin = new ZipInputStream(new BufferedInputStream(raw, 1 << 20))) {
            for (ZipEntry e; (e = zin.getNextEntry()) != null; ) {
                File out = new File(dir, e.getName());
                if (!out.getCanonicalPath().startsWith(dirPath)) continue;
                if (e.isDirectory()) { out.mkdirs(); continue; }
                out.getParentFile().mkdirs();
                try (OutputStream os = new FileOutputStream(out)) {
                    for (int n; (n = zin.read(buf)) > 0; ) os.write(buf, 0, n);
                }
            }
        }
        try (OutputStream os = new FileOutputStream(marker)) { os.write(stamp.getBytes("UTF-8")); }
    }

    static String readLine(File f) {
        try (BufferedReader r = new BufferedReader(new InputStreamReader(new java.io.FileInputStream(f), "UTF-8"))) {
            String s = r.readLine();
            return s == null ? "" : s.trim();
        } catch (IOException e) {
            return null;
        }
    }

    static String readAll(File f) {
        try (InputStream in = new java.io.FileInputStream(f)) {
            java.io.ByteArrayOutputStream out = new java.io.ByteArrayOutputStream();
            byte[] buf = new byte[4096];
            for (int n; (n = in.read(buf)) > 0; ) out.write(buf, 0, n);
            return out.toString("UTF-8");
        } catch (IOException e) {
            return null;
        }
    }

    static void deleteTree(File f) {
        File[] kids = f.listFiles();
        if (kids != null) for (File k : kids) deleteTree(k);
        f.delete();
    }

    static void writeFailure(File status, String why) {
        try (OutputStream os = new FileOutputStream(status)) {
            os.write(("{\"result\": " + org.json.JSONObject.quote(why) + "}").getBytes("UTF-8"));
        } catch (IOException ignored) { }
    }
}
