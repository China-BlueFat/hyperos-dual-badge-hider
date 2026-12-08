package com.example.dualicontransparent;

import android.app.Application;
import android.content.Context;
import android.util.Log;

import io.github.libxposed.api.XposedModule;
import io.github.libxposed.api.XposedModuleInterface;
import io.github.libxposed.api.XposedInterface;

/**
 * LSPosed modern API 102 entry.
 *
 * HyperOS 4's com.miui.home has NO classes.dex (Flutter/Rust). The dual-app
 * badge is a PNG asset in the launcher APK that Flutter reads through the
 * native AAssetManager API. We install a native companion library into the
 * launcher process that hooks AAssetManager_open/getBuffer/getLength/read and
 * swaps that badge PNG for a transparent image in memory.
 *
 * Timing: install the native hook when Application.onCreate runs -- at that
 * point we have a valid Context and the Flutter engine has not yet rendered
 * the icons.
 */
public final class HookEntry extends XposedModule {

    private static final String TAG = "BadgeAssetHook";
    private static final String LOG_PATH = "/sdcard/Download/dualbadge_log.txt";

    private static void log(String msg) {
        Log.i(TAG, msg);
        try {
            java.io.FileOutputStream os = new java.io.FileOutputStream(LOG_PATH, true);
            os.write((msg + "\n").getBytes("UTF-8"));
            os.close();
        } catch (Throwable ignored) {
        }
    }

    @Override
    public void onModuleLoaded(XposedModuleInterface.ModuleLoadedParam param) {
        log("module loaded in process=" + param.getProcessName());
        // LSPosed native hook only calls native_init when this exact library is
        // dlopen'ed. Registering it in native_init.list is not enough: the
        // module class itself must trigger System.loadLibrary.
        try {
            System.loadLibrary("badgenative");
            log("System.loadLibrary(badgenative) OK");
        } catch (Throwable t) {
            log("System.loadLibrary(badgenative) FAILED: " + t);
        }
    }

    @Override
    public void onPackageReady(XposedModuleInterface.PackageReadyParam param) {
        if (!"com.miui.home".equals(param.getPackageName())) return;
        log("launcher package ready, hooking Application.onCreate");
        try {
            Class<?> appCls = Application.class;
            java.lang.reflect.Method onCreate = appCls.getDeclaredMethod("onCreate");
            hook(onCreate).intercept(new XposedInterface.Hooker() {
                @Override
                public Object intercept(XposedInterface.Chain chain) throws Throwable {
                    Object result = chain.proceed();
                    Object self = chain.getThisObject();
                    if (self instanceof Context) {
                        log("Application.onCreate fired, installing native hook");
                        NativeHook.install((Context) self);
                    } else {
                        log("Application.onCreate thisObject not a Context: " + self);
                    }
                    return result;
                }
            });
            log("Application.onCreate hook registered");
        } catch (Throwable t) {
            log("failed to hook Application.onCreate: " + t);
        }
    }
}
