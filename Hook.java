package com.spoof.ff;

import android.content.pm.InstallSourceInfo;
import android.content.pm.PackageInfo;
import java.lang.reflect.Field;
import java.util.Arrays;
import java.util.List;
import de.robv.android.xposed.IXposedHookLoadPackage;
import de.robv.android.xposed.XC_MethodHook;
import de.robv.android.xposed.XposedBridge;
import de.robv.android.xposed.callbacks.XC_LoadPackage;

public class Hook implements IXposedHookLoadPackage {
    @Override
    public void handleLoadPackage(XC_LoadPackage.LoadPackageParam lpparam) throws Throwable {
        Class<?> apm = Class.forName("android.app.ApplicationPackageManager", false, lpparam.classLoader);
        XC_MethodHook hook = new XC_MethodHook() {
            @Override
            protected void afterHookedMethod(MethodHookParam param) throws Throwable {
                Object res = param.getResult();
                if (res instanceof PackageInfo) {
                    PackageInfo info = (PackageInfo) res;
                    if ("com.dts.freefiremax".equals(info.packageName)) {
                        info.versionName = "2.133.1";
                        info.versionCode = 2019119999;
                    }
                } else if (res instanceof List) {
                    for (Object obj : (List<?>) res) {
                        if (obj instanceof PackageInfo) {
                            PackageInfo info = (PackageInfo) obj;
                            if ("com.dts.freefiremax".equals(info.packageName)) {
                                info.versionName = "2.133.1";
                                info.versionCode = 2019119999;
                            }
                        }
                    }
                }
            }
        };
        XposedBridge.hookAllMethods(apm, "getPackageInfo", hook);
        XposedBridge.hookAllMethods(apm, "getPackageInfoAsUser", hook);
        XposedBridge.hookAllMethods(apm, "getInstalledPackages", hook);
        XposedBridge.hookAllMethods(apm, "getInstalledPackagesAsUser", hook);

        XposedBridge.hookAllMethods(apm, "getInstallerPackageName", new XC_MethodHook() { @Override protected void afterHookedMethod(MethodHookParam p) { if ("com.dts.freefiremax".equals(p.args)) p.setResult("com.android.vending"); } }); XposedBridge.hookAllMethods(apm, "getInstallSourceInfo", new XC_MethodHook() {
            @Override
            protected void afterHookedMethod(MethodHookParam param) throws Throwable {
                if (param.args != null && Arrays.asList(param.args).contains("com.dts.freefiremax")) {
                    Object res = param.getResult();
                    if (res != null) {
                        setField(res, "mInitiatingPackageName", "com.android.vending");
                        setField(res, "mOriginatingPackageName", "com.android.vending");
                        setField(res, "mInstallingPackageName", "com.android.vending");
                        setField(res, "mPackageSource", 2);
                    }
                }
            }
        });
    }

    private static void setField(Object obj, String name, Object val) {
        try {
            Field f = obj.getClass().getDeclaredField(name);
            f.setAccessible(true);
            f.set(obj, val);
        } catch (Throwable ignored) {}
    }
}
