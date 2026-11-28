#!/system/bin/sh
PKG_XML="/data/system/packages.xml"
TMP_XML="/data/local/tmp/ffspoof_pkg.xml"
BAK_XML="/data/local/tmp/ffspoof_pkg.bak"

[ -f "$PKG_XML" ] || exit 0
command -v abx2xml >/dev/null 2>&1 || exit 0
command -v xml2abx >/dev/null 2>&1 || exit 0

cp -f "$PKG_XML" "$BAK_XML"

if abx2xml "$PKG_XML" "$TMP_XML" 2>/dev/null && grep -q 'name="com.dts.freefiremax"' "$TMP_XML"; then
    sed -i -E '/<package [^>]*name="com\.dts\.freefiremax"/ {
        s/version="[0-9]+"/version="2019119999"/g
        s/versionName="[^"]+"/versionName="2.233.1"/g
        s/installer="[^"]*"/installer="com.android.vending"/g
        s/installInitiator="[^"]*"/installInitiator="com.android.vending"/g
        s/packageSource="[0-9]+"/packageSource="2"/g
    }' "$TMP_XML"

    # Jika atribut installer/packageSource belum ada di tag package, sisipkan
    sed -i -E '/<package [^>]*name="com\.dts\.freefiremax"/ {
        /installer=/! s/name="com\.dts\.freefiremax"/name="com.dts.freefiremax" installer="com.android.vending" installInitiator="com.android.vending"/
        /packageSource=/! s/name="com\.dts\.freefiremax"/name="com.dts.freefiremax" packageSource="2"/
    }' "$TMP_XML"

    if xml2abx "$TMP_XML" "$PKG_XML" 2>/dev/null; then
        chown 1000:1000 "$PKG_XML"
        chmod 0640 "$PKG_XML"
        restorecon "$PKG_XML" 2>/dev/null
    else
        cp -f "$BAK_XML" "$PKG_XML"
        chown 1000:1000 "$PKG_XML"
        chmod 0640 "$PKG_XML"
    fi
fi

rm -f "$TMP_XML" "$BAK_XML"
