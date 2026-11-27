package com.spoof.ff;

import android.content.pm.PackageInfo;
import java.util.Arrays;
import de.robv.android.xposed.IXposedHookLoadPackage;
import de.robv.android.xposed.XC_MethodHook;
import de.robv.android.xposed.XposedBridge;
import de.robv.android.xposed.callbacks.XC_LoadPackage;

public class Hook implements IXposedHookLoadPackage {
    @Override
    public void handleLoadPackage(XC_LoadPackage.LoadPackageParam lpparam) throws Throwable {
        if (!"com.android.settings".equals(lpparam.packageName)) return;

        Class<?> apm = Class.forName("android.app.ApplicationPackageManager", false, lpparam.classLoader);
        XC_MethodHook hook = new XC_MethodHook() {
            @Override
            protected void afterHookedMethod(MethodHookParam param) throws Throwable {
                if (param.args != null && Arrays.asList(param.args).contains("com.dts.freefiremax")) {
                    PackageInfo info = (PackageInfo) param.getResult();
                    if (info != null) {
                        info.versionName = "2.133.1";
                    }
                }
            }
        };
        XposedBridge.hookAllMethods(apm, "getPackageInfo", hook);
        XposedBridge.hookAllMethods(apm, "getPackageInfoAsUser", hook);
    }
}
