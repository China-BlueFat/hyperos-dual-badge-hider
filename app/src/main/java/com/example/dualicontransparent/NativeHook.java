package com.example.dualicontransparent;

import android.content.Context;
import android.content.pm.ApplicationInfo;
import android.util.Log;

import java.io.File;
import java.io.FileOutputStream;
import java.io.InputStream;
import java.io.OutputStream;
import java.io.PrintWriter;
import java.io.StringWriter;

/**
 * Loads the bundled native libraries from THIS MODULE's own APK into the
 * launcher process. The so files live in the module's assets, so we must build
 * a Context for the module package (createPackageContext), NOT use the launcher
 * Context's assets -- the launcher APK has no such assets.
 */
public final class NativeHook {
    private static final String TAG = "BadgeAssetHook";
    private static final String MODULE_PKG = "com.example.dualicontransparent";
    private static final String LOG_PATH = "/sdcard/Download/dualbadge_log.txt";
    private static boolean loaded = false;

    private static void log(String msg) {
        Log.i(TAG, msg);
        try {
            FileOutputStream os = new FileOutputStream(LOG_PATH, true);
            os.write((msg + "\n").getBytes("UTF-8"));
            os.close();
        } catch (Throwable ignored) {
        }
    }

    public static void install(Context launcherCtx) {
        if (loaded) return;
        try {
            log("install() begin, launcherCtx=" + launcherCtx);

            // Build a Context for the MODULE package so getAssets() reads the
            // module APK (which actually contains the .so files).
            Context moduleCtx = null;
            try {
                moduleCtx = launcherCtx.createPackageContext(MODULE_PKG, 0);
                log("moduleCtx=" + moduleCtx);
            } catch (Throwable t) {
                log("createPackageContext failed: " + t);
            }
            if (moduleCtx == null) {
                log("ABORT: cannot get module context, so assets unreachable");
                return;
            }

            File dir = new File(launcherCtx.getCacheDir(), "dualbadge_libs");
            if (!dir.exists() && !dir.mkdirs()) {
                log("cannot create lib dir " + dir);
                return;
            }
            File shadow = new File(dir, "libshadowhook.so");
            File badge = new File(dir, "libbadgehook.so");

            extract(moduleCtx, "libshadowhook.so", shadow);
            extract(moduleCtx, "libbadgehook.so", badge);
            log("extracted shadow=" + shadow.length() + " badge=" + badge.length());

            // shadowhook must be loaded first (badgehook links against it).
            System.load(shadow.getAbsolutePath());
            log("loaded libshadowhook.so");
            System.load(badge.getAbsolutePath());
            log("loaded libbadgehook.so");
            init();
            loaded = true;
            log("native badge hook installed OK");
        } catch (Throwable t) {
            StringWriter sw = new StringWriter();
            t.printStackTrace(new PrintWriter(sw));
            log("native install FAILED:\n" + sw);
        }
    }

    private static void extract(Context moduleCtx, String assetName, File out) throws Exception {
        InputStream in = null;
        OutputStream os = null;
        try {
            in = moduleCtx.getAssets().open(assetName);
            os = new FileOutputStream(out);
            byte[] buf = new byte[8192];
            int n;
            while ((n = in.read(buf)) > 0) os.write(buf, 0, n);
        } finally {
            if (in != null) in.close();
            if (os != null) os.close();
        }
        out.setReadable(true, false);
        out.setExecutable(true, false);
    }

    private static native void init();
}
