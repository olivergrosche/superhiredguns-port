#!/usr/bin/env bash
# Android build without Gradle and without SDL: NDK clang -> libhiredguns.so, javac + d8 for the one small Java class, aapt2, zipalign, apksigner.
# Output: android/out/superhiredguns.apk (arm64-v8a, Android 8 or newer). It holds no game files; the app takes over the player's own copy on its first start.
#   HG_BUNDLE=<folder with the installed game>  personal build with the game files inside -> out/privat/superhiredguns-privat.apk. NEVER hand it on.
#   HG_PACKAGE=<name>                           other package name for tests; such a build is always silent.
#   HG_ID=<name>                                package name of a release, so that it can stand beside a personal build.
# Paths: ANDROID_HOME (NDK 29.0.14206865, build-tools 35, platform 35), JDK_HOME (JDK 17). Signing: HG_KEYSTORE + HG_KS_PASS, else a local key with a random password is made once (keystore/).
# Icon: res/mipmap-xxxhdpi/ic_launcher_fg.png (432x432, not in the repository); without it the app gets a plain grey one.
#   HG_ICON=<picture>                           another one, for releases
set -euo pipefail
A="$(cd "$(dirname "$0")" && pwd)"; P="$A/.."
SDK="${ANDROID_HOME:-$HOME/dev/android-sdk}"; NDK="$SDK/ndk/29.0.14206865"; BT="$SDK/build-tools/35.0.0"; JAR="$SDK/platforms/android-35/android.jar"
CC="$NDK/toolchains/llvm/prebuilt/windows-x86_64/bin/aarch64-linux-android26-clang.cmd"; GLUE="$NDK/sources/android/native_app_glue"
export PATH="${JDK_HOME:-$HOME/dev/jdk17}/bin:$PATH"
OUT="$A/out"; B="$OUT/build"; KS="${HG_KEYSTORE:-$A/keystore/hiredguns.keystore}"; KW="$(dirname "$KS")/passwort.txt"      # key and password stay out of the repository
APK="$OUT/superhiredguns.apk"; DEF=(); LINK=()
if [ -n "${HG_BUNDLE:-}" ]; then mkdir -p "$OUT/privat"; APK="$OUT/privat/superhiredguns-privat.apk"; fi
if [ -n "${HG_PACKAGE:-}" ]; then DEF+=(-DHG_SILENT); APK="${APK%.apk}-test.apk"; fi
LINK+=(--rename-manifest-package "${HG_PACKAGE:-${HG_ID:-org.super7.superhiredguns}}")
rm -rf "$A/out/build"; mkdir -p "$B/lib/arm64-v8a" "$B/classes" "$B/assets"
(cd "$P" && py -3 -I embed.py)
W="-Wall -Wextra -Wno-missing-field-initializers -Wno-sign-compare -Wno-unused-const-variable"; O=()
for f in main gfx world gen monster orders gear block front touch items win sound data text import start net wan sync; do
  D=(); [ "$f" = main ] && D=(-Dmain=hg_main)
  "$CC" -c -O2 -std=gnu11 -fsigned-char -fPIC $W "${DEF[@]}" "${D[@]}" -I"$A/sdl" "$P/src/$f.c" -o "$B/$f.o" & O+=("$B/$f.o")
done
for f in android; do "$CC" -c -O2 -std=gnu11 -fsigned-char -fPIC $W "${DEF[@]}" -I"$A/sdl" -I"$GLUE" "$A/src/$f.c" -o "$B/$f.o" & O+=("$B/$f.o"); done
"$CC" -c -O2 -fPIC -I"$GLUE" "$GLUE/android_native_app_glue.c" -o "$B/glue.o" & O+=("$B/glue.o")
for j in $(jobs -p); do wait "$j"; done
"$CC" -shared -Wl,-z,max-page-size=16384 -Wl,-soname,libhiredguns.so "${O[@]}" -u ANativeActivity_onCreate -landroid -llog -lEGL -lGLESv3 -laaudio -lz -lm -ldl -o "$B/lib/arm64-v8a/libhiredguns.so"
"$NDK/toolchains/llvm/prebuilt/windows-x86_64/bin/llvm-strip.exe" "$B/lib/arm64-v8a/libhiredguns.so"
javac -source 8 -target 8 -Xlint:-options -bootclasspath "$(cygpath -m "$JAR")" -d "$(cygpath -m "$B/classes")" "$(cygpath -m "$A/java/org/super7/hiredguns/Main.java")"
(cd "$B" && java -cp "$(cygpath -m "$BT/lib/d8.jar")" com.android.tools.r8.D8 --release --min-api 26 --lib "$(cygpath -m "$JAR")" --output . classes/org/super7/hiredguns/*.class)
cp -r "$A/res" "$B/res"
if [ -n "${HG_ICON:-}" ]; then rm -f "$B/res/mipmap-xxxhdpi/ic_launcher_fg.png"; mkdir -p "$B/res/mipmap-xxxhdpi"; cp "$HG_ICON" "$B/res/mipmap-xxxhdpi/ic_launcher_fg.png"; fi
[ -f "$B/res/mipmap-xxxhdpi/ic_launcher_fg.png" ] || (mkdir -p "$B/res/mipmap-xxxhdpi"; cd "$B/res/mipmap-xxxhdpi" && py -3 -I -c "import struct, zlib; c = lambda t, d: struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d)); open('ic_launcher_fg.png', 'wb').write(b'\x89PNG\r\n\x1a\n' + c(b'IHDR', struct.pack('>IIBBBBB', 432, 432, 8, 0, 0, 0, 0)) + c(b'IDAT', zlib.compress((b'\0' + b'\x70' * 432) * 432)) + c(b'IEND', b''))"; echo "no icon there: plain grey one")
"$BT/aapt2.exe" compile --dir "$B/res" -o "$B/res.zip"
sed "s/android:label=\"SuperHiredGuns\"/android:label=\"${HG_NAME:-SuperHiredGuns}\"/" "$A/AndroidManifest.xml" > "$B/AndroidManifest.xml"
"$BT/aapt2.exe" link -o "$B/base.apk" -I "$JAR" --manifest "$B/AndroidManifest.xml" -R "$B/res.zip" --min-sdk-version 26 --target-sdk-version 35 "${LINK[@]}"
cp "${HG_GUNS:-$P/../waffen/waffen_rechts.dat}" "$B/assets/waffen_rechts.dat"
(cd "$B" && py -3 -I - "${HG_BUNDLE:+$(cygpath -m "${HG_BUNDLE:-}")}" <<'PY'
import sys, os, zipfile
if sys.argv[1]:
    with zipfile.ZipFile('assets/daten.zip', 'w', zipfile.ZIP_DEFLATED) as z:
        for d, _, fs in os.walk(sys.argv[1]):
            for f in fs:
                p = os.path.join(d, f); n = os.path.relpath(p, sys.argv[1]).replace('\\', '/')
                if n.split('/')[0] in ('Hired Guns', 'Atmos', 'ChSelect', 'CharactersGfx', 'Front', 'Game', 'Languages', 'Maps', 'MonstersGfx', 'Static', 'Styles', 'World'): z.write(p, n)
with zipfile.ZipFile('base.apk', 'a') as z:
    z.write('classes.dex', 'classes.dex', zipfile.ZIP_DEFLATED); z.write('lib/arm64-v8a/libhiredguns.so', 'lib/arm64-v8a/libhiredguns.so', zipfile.ZIP_DEFLATED)
    for f in os.listdir('assets'): z.write('assets/' + f, 'assets/' + f, zipfile.ZIP_STORED)
PY
)
"$BT/zipalign.exe" -f -p 4 "$B/base.apk" "$B/aligned.apk"
if [ ! -f "$KS" ] && [ -z "${HG_KS_PASS:-}" ]; then mkdir -p "$(dirname "$KS")"; py -3 -I -c "import secrets; print(secrets.token_hex(16))" | tr -d '\r\n' > "$KW"; fi
KP="${HG_KS_PASS:-$(cat "$KW")}"
if [ ! -f "$KS" ]; then mkdir -p "$(dirname "$KS")"; keytool -genkeypair -keystore "$KS" -storepass "$KP" -keypass "$KP" -alias hiredguns -keyalg RSA -keysize 2048 -validity 10000 -dname "CN=Hired Guns Port" >/dev/null 2>&1; fi
java -jar "$(cygpath -m "$BT/lib/apksigner.jar")" sign --ks "$(cygpath -m "$KS")" --ks-pass "pass:$KP" --key-pass "pass:$KP" --out "$(cygpath -m "$APK")" "$(cygpath -m "$B/aligned.apk")"
rm -f "$APK.idsig"; ls -l "$APK"
