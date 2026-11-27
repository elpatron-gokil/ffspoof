package com.spoof.ff;

import android.content.pm.PackageInfo;
import java.util.Arrays;
import java.util.List;
import de.robv.android.xposed.IXposedHookLoadPackage;
import de.robv.android.xposed.XC_MethodHook;
import de.robv.android.xposed.XposedBridge;
import de.robv.android.xposed.callbacks.XC_LoadPackage;

public class Hook implements IXposedHookLoadPackage {
    @:÷«®'^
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
                    }
                } else if (res instanceof List) {
                    for (Object obj : (List<?>) res) {
                        if (obj instanceof PackageInfo) {
                            PackageInfo info = (PackageInfo) obj;
                            if ("com.dts.freefiremax".equals(info.packageName)) {
                                info.versionName = "2.133.1";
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
    }
}
