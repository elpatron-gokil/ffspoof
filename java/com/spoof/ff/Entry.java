package com.spoof.ff;

import android.content.pm.PackageInfo;
import android.os.Build;
import java.lang.reflect.Field;
import java.lang.reflect.Method;
import java.util.List;

public class Entry {
    public static native void hookMethod(Method target, Method callback);

    private static void patchPkgInfo(Object res) {
        if (res instanceof PackageInfo) {
            PackageInfo info = (PackageInfo) res;
            if ("com.dts.freefiremax".equals(info.packageName)) {
                info.versionName = "2.233.1";
                info.versionCode = 2019119999;
                if (Build.VERSION.SDK_INT >= 28) {
                    info.setLongVersionCode(2019119999L);
                }
            }
        } else if (res instanceof List) {
            for (Object item : (List<?>) res) {
                patchPkgInfo(item);
            }
        }
    }

    public static Object onGetPackageInfo(Object[] args) throws Throwable {
        Method orig = (Method) args[0];
        Object thiz = args[1];
        Object[] mArgs = new Object[args.length - 2];
        System.arraycopy(args, 2, mArgs, 0, mArgs.length);
        Object res = orig.invoke(thiz, mArgs);
        patchPkgInfo(res);
        return res;
    }

    public static Object onGetInstaller(Object[] args) throws Throwable {
        Method orig = (Method) args[0];
        Object thiz = args[1];
        Object[] mArgs = new Object[args.length - 2];
        System.arraycopy(args, 2, mArgs, 0, mArgs.length);
        if (mArgs.length > 0 && "com.dts.freefiremax".equals(mArgs[0])) {
            return "com.android.vending";
        }
        return orig.invoke(thiz, mArgs);
    }

    public static Object onGetInstallSource(Object[] args) throws Throwable {
        Method orig = (Method) args[0];
        Object thiz = args[1];
        Object[] mArgs = new Object[args.length - 2];
        System.arraycopy(args, 2, mArgs, 0, mArgs.length);
        Object res = orig.invoke(thiz, mArgs);
        if (res != null && mArgs.length > 0 && "com.dts.freefiremax".equals(mArgs[0])) {
            setField(res, "mInitiatingPackageName", "com.android.vending");
            setField(res, "mOriginatingPackageName", "com.android.vending");
            setField(res, "mInstallingPackageName", "com.android.vending");
            setField(res, "mPackageSource", 2);
        }
        return res;
    }

    private static void setField(Object obj, String name, Object val) {
        try {
            Field f = obj.getClass().getDeclaredField(name);
            f.setAccessible(true);
            f.set(obj, val);
        } catch (Throwable ignored) {}
    }

    public static void init() {
        try {
            Class<?> apm = Class.forName("android.app.ApplicationPackageManager");
            Method cbPkg = Entry.class.getDeclaredMethod("onGetPackageInfo", Object[].class);
            Method cbInst = Entry.class.getDeclaredMethod("onGetInstaller", Object[].class);
            Method cbSrc = Entry.class.getDeclaredMethod("onGetInstallSource", Object[].class);

            for (Method m : apm.getDeclaredMethods()) {
                String n = m.getName();
                if (n.equals("getPackageInfo") || n.equals("getPackageInfoAsUser") ||
                    n.equals("getInstalledPackages") || n.equals("getInstalledPackagesAsUser")) {
                    hookMethod(m, cbPkg);
                } else if (n.equals("getInstallerPackageName")) {
                    hookMethod(m, cbInst);
                } else if (n.equals("getInstallSourceInfo")) {
                    hookMethod(m, cbSrc);
                }
            }
        } catch (Throwable ignored) {}
    }
}
