package net.openee64.game.controls;

import android.content.Context;

import org.json.JSONException;
import org.json.JSONObject;

import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.IOException;
import java.io.InputStream;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

/**
 * Ready-made control layouts with an explanation for the player. Built-in ones ship in the APK (assets/presets,
 * from android/presets); the player's own are saved in the app's files folder (Presets/, reachable with adb pull,
 * so a layout made on a phone can be copied into android/presets and shipped). A preset is an ordinary profile
 * file: its name, and its explanation in meta.description.
 */
public final class Presets {
    private Presets() {}

    public static final String ASSET_DIR = "presets";
    public static final String USER_DIR = "Presets";

    public static final class Entry {
        public final String name;
        public final String description;
        public final String asset;   // the built-in's asset path, or null
        public final File file;      // the player's own file, or null
        Entry(String name, String description, String asset, File file) {
            this.name = name; this.description = description; this.asset = asset; this.file = file;
        }
        public boolean builtIn() { return asset != null; }
    }

    private static String read(InputStream in) throws IOException {
        ByteArrayOutputStream out = new ByteArrayOutputStream();
        byte[] buf = new byte[8192];
        for (int n; (n = in.read(buf)) > 0; ) out.write(buf, 0, n);
        return new String(out.toByteArray(), StandardCharsets.UTF_8);
    }

    private static Entry entry(JSONObject o, String fallback, String asset, File file) {
        JSONObject meta = o.optJSONObject("meta");
        String desc = meta == null ? "" : meta.optString("description", "");
        return new Entry(o.optString("name", fallback), desc, asset, file);
    }

    private static String stem(String fileName) {
        return fileName.endsWith(".json") ? fileName.substring(0, fileName.length() - 5) : fileName;
    }

    public static File userDir(Context ctx) {
        File root = ctx.getExternalFilesDir(null);
        return root == null ? null : new File(root, USER_DIR);
    }

    /** The built-in presets (by file name), then the player's own (by file name). Unreadable files are left out. */
    public static List<Entry> list(Context ctx) {
        ArrayList<Entry> out = new ArrayList<>();
        try {
            String[] names = ctx.getAssets().list(ASSET_DIR);
            if (names != null) {
                Arrays.sort(names);
                for (String n : names) {
                    if (!n.endsWith(".json")) continue;
                    String path = ASSET_DIR + "/" + n;
                    try (InputStream in = ctx.getAssets().open(path)) {
                        out.add(entry(new JSONObject(read(in)), stem(n), path, null));
                    } catch (IOException | JSONException ignored) { }
                }
            }
        } catch (IOException ignored) { }
        File dir = userDir(ctx);
        File[] files = dir == null ? null : dir.listFiles();
        if (files != null) {
            Arrays.sort(files);
            for (File f : files) {
                if (!f.isFile() || !f.getName().endsWith(".json")) continue;
                try (InputStream in = new FileInputStream(f)) {
                    out.add(entry(new JSONObject(read(in)), stem(f.getName()), null, f));
                } catch (IOException | JSONException ignored) { }
            }
        }
        return out;
    }

    public static Profile load(Context ctx, Entry e) throws IOException, JSONException {
        try (InputStream in = e.builtIn() ? ctx.getAssets().open(e.asset) : new FileInputStream(e.file)) {
            return Profile.fromJson(new JSONObject(read(in)));
        }
    }

    /** Saves a copy of the profile as the player's preset under this name and explanation -> its file. */
    public static File save(Context ctx, Profile current, String name, String description)
            throws IOException, JSONException {
        File dir = userDir(ctx);
        if (dir == null) throw new IOException("no external files folder");
        if (!dir.isDirectory() && !dir.mkdirs()) throw new IOException("cannot make " + dir);
        String safe = name.trim().replaceAll("[^A-Za-z0-9 _.-]", "_").replaceAll("\\s+", " ").trim();
        if (safe.isEmpty()) safe = "preset";
        Profile p = current.copy();
        p.name = name.trim().isEmpty() ? safe : name.trim();
        p.meta = new JSONObject(p.meta.toString());
        p.meta.put("description", description.trim());
        File f = new File(dir, safe + ".json");
        p.save(f);
        new File(f.getPath() + ".bak").delete();   // (the profile writer's backup: not a preset of its own)
        return f;
    }
}
