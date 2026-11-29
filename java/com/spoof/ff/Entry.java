package com.spoof.ff;
import android.content.pm.PackageInfo;
import android.os.Build;
import java.lang.reflect.*;
import java.util.List;
public class Entry {
    public static native void hookMethod(Method t, Method cb);
    private static void patch(Object r) {
        if (r instanceof PackageInfo) {
            PackageInfo i = (PackageInfo) r;
            if ("com.dts.freefiremax".equals(i.packageName)) {
                i.versionName = "2.233.1";
                i.versionCode = 2019119999;
                if (Build.VERSION.SDK_INT >= 28) i.setLongVersionCode(2019119999L);
            }
        } else if (r instanceof List) for (Object x : (List<?>) r) patch(x);
    }
    public static Object onGetPkg(Object[] a) throws Throwable {
        Object[] m = new Object[a.length - 2];
        System.arraycopy(a, 2, m, 0, m.length);
        Object r = ((Method) a[0]).invoke(a[1], m);
        patch(r); return r;
    }
    public static Object onGetInst(Object[] a) throws Throwable {
        Object[] m = new Object[a.length - 2];
        System.arraycopy(a, 2, m, 0, m.length);
        if (m.length > 0 && "com.dts.freefiremax".equals(m[0])) return "com.android.vending";
        return ((Method) a[0]).invoke(a[1], m);
    }
    public static Object onGetSrc(Object[] a) throws Throwable {
        Object[] m = new Object[a.length - 2];
        System.arraycopy(a, 2, m, 0, m.length);
        Object r = ((Method) a[0]).invoke(a[1], m);
        if (r != null && m.length > 0 && "com.dts.freefiremax".equals(m[0])) {
            for (String f : new String[]{"mInitiatingPackageName","mOriginatingPackageName","mInstallingPackageName"}) {
                try { Field x = r.getClass().getDeclaredField(f); x.setAccessible(true); x.set(r, "com.android.vending"); } catch (Throwable ignored) {}
            for (Method m : c.getDeclaredMethods()) {
                String n = m.getName();
                if (n.equals("getPackageInfo") || n.equals("getPackageInfoAsUser") ||
                    n.equals("getInstalledPackages") || n.equals("getInstalledPackagesAsUser")) hookMethod(m, p);
                else if (n.equals("getInstallerPackageName")) hookMethod(m, i);
                else if (n.equals("getInstallSourceInfo")) hookMethod(m, s);
            }
        } catch (Throwable ignored) {}
    }
}
