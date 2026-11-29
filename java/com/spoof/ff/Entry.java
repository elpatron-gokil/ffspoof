package com.spoof.ff;
import android.content.pm.PackageInfo;
import android.os.Build;
import java.lang.reflect.*;
import java.util.*;

public class Entry {
    public static native Method hookMethod(Method t, Object hooker, Method cb);
    private static final Map<Member, Method> backups = new HashMap<>();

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
    public Object onGetPkg(Object[] a) throws Throwable {
        Method b = backups.get((Member) a[0]);
        Object[] m = new Object[a.length - 2];
        System.arraycopy(a, 2, m, 0, m.length);
        Object r = b.invoke(a[1], m);
        patch(r);
        return r;
    }
    public Object onGetInst(Object[] a) throws Throwable {
        Method b = backups.get((Member) a[0]);
        Object[] m = new Object[a.length - 2];
        System.arraycopy(a, 2, m, 0, m.length);
        if (m.length > 0 && "com.dts.freefiremax".equals(m[0])) return "com.android.vending";
        return b.invoke(a[1], m);
    }
    public Object onGetSrc(Object[] a) throws Throwable {
        Method b = backups.get((Member) a[0]);
        Object[] m = new Object[a.length - 2];
        System.arraycopy(a, 2, m, 0, m.length);
        Object r = b.invoke(a[1], m);
        if (r != null && m.length > 0 && "com.dts.freefiremax".equals(m[0])) {
            for (String f : new String[]{"mInitiatingPackageName","mOriginatingPackageName","mInstallingPackageName"}) {
                try { Field x = r.getClass().getDeclaredField(f); x.setAccessible(true); x.set(r, "com.android.vending"); } catch (Throwable ignored) {}
            }
            try { Field x = r.getClass().getDeclaredField("mPackageSource"); x.setAccessible(true); x.set(r, 2); } catch (Throwable ignored) {}
        }
        return r;
    }
    public static void init() {
        try {
            Entry h = new Entry();
            Class<?> c = Class.forName("android.app.ApplicationPackageManager");
            Method p = Entry.class.getDeclaredMethod("onGetPkg", Object[].class);
            Method i = Entry.class.getDeclaredMethod("onGetInst", Object[].class);
            Method s = Entry.class.getDeclaredMethod("onGetSrc", Object[].class);
            for (Method m : c.getDeclaredMethods()) {
                String n = m.getName();
                Method cb = null;
                if (n.equals("getPackageInfo") || n.equals("getPackageInfoAsUser") || n.equals("getInstalledPackages") || n.equals("getInstalledPackagesAsUser")) cb = p;
                else if (n.equals("getInstallerPackageName")) cb = i;
                else if (n.equals("getInstallSourceInfo")) cb = s;
                if (cb != null) {
                    Method b = hookMethod(m, h, cb);
                    if (b != null) backups.put(m, b);
                }
            }
        } catch (Throwable ignored) {}
    }
}
