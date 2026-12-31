#!/usr/bin/env bash
# Mac build, to be run on a Mac with the Command Line Tools (xcode-select --install): mac/build.sh  -> build-mac/SuperHiredGuns.app, build-mac/hgtest-dev (tests)
# SDL3=<folder with the source of SDL 3.4> (default ~/dev/sdl3); it is compiled once and linked in. ARCHS="arm64" builds faster for tests; default is for Apple and Intel.
set -euo pipefail
cd "$(dirname "$0")/.."; S="${SDL3:-$HOME/dev/sdl3}"; O=build-mac; ARCHS="${ARCHS:-arm64 x86_64}"; V="${VERSION:-0.17.0}"
A=(); for a in $ARCHS; do A+=(-arch "$a"); done
MIN=(-mmacosx-version-min=11.0); LIB="$O/sdl-${ARCHS// /-}/libSDL3.a"; export ZERO_AR_DATE=1
if [ ! -f "$LIB" ]; then
  D="$(dirname "$LIB")"; mkdir -p "$D/o" "$D/inc/SDL3"; echo "SDL3 wird uebersetzt ..."
  printf '#define SDL_VENDOR_INFO "static"\n#define SDL_REVISION "SDL-3.4-static"\n' > "$D/inc/SDL3/SDL_revision.h"
  sed "s#^#$S/#" mac/sdl3-dateien.txt > "$D/files"                    # the list of the Xcode project of SDL 3.4.14
  n=0; while read -r f; do
    b="$D/o/$(echo "${f#"$S"/src/}" | tr '/' '_').o"; X=(); case "$f" in *.m) X=(-fobjc-arc);; esac
    clang -c -O2 -w "${A[@]}" "${MIN[@]}" "${X[@]+"${X[@]}"}" -DSDL_STATIC_LIB -I"$D/inc" -I"$S/include" -I"$S/include/build_config" -I"$S/src" -I"$S/src/video/khronos" -I"$S/src/hidapi/hidapi" "$f" -o "$b" 2> "$b.txt" || { echo "FEHLER $f"; head -5 "$b.txt"; rm -f "$b"; touch "$D/fehler"; } &
    n=$((n + 1)); [ $((n % 10)) -ne 0 ] || wait
  done < "$D/files"; wait; [ ! -f "$D/fehler" ] || { rm -f "$D/fehler"; exit 1; }
  find "$D/o" -name '*.txt' -delete; rm -f "$LIB"; libtool -static -no_warning_for_no_symbols -o "$LIB" "$D"/o/*.o
fi
python3 embed.py
N="${HG_NAME:-SuperHiredGuns}"                                    # HG_NAME: a test build that stands beside the normal one, with a folder of its own
F=(src/main.c src/gfx.c src/world.c src/gen.c src/monster.c src/orders.c src/gear.c src/block.c src/front.c src/touch.c src/items.c src/win.c src/sound.c src/data.c src/text.c src/import.c src/start.c src/net.c src/wan.c src/sync.c sdl3/sdl3.c)
FW=(); for f in AppKit OpenGL CoreAudio AudioToolbox AVFoundation CoreMedia CoreVideo Carbon IOKit ForceFeedback GameController CoreHaptics Metal QuartzCore UniformTypeIdentifiers Foundation CoreFoundation CoreGraphics; do FW+=(-framework "$f"); done
W=(-Wall -Wextra -Wno-missing-field-initializers -Wno-sign-compare -Wno-unused-const-variable -Wno-misleading-indentation -Wno-deprecated-declarations -Wno-gnu-statement-expression)
P=(); mkdir -p "$O/o"; for f in "${F[@]}" mac/pick.m; do
  o="$O/o/$(basename "$f").o"; X=(-std=gnu11); case "$f" in *.m) X=(-fobjc-arc);; esac
  clang -c -O2 "${A[@]}" "${MIN[@]}" "${X[@]}" "${W[@]}" -DGL_SILENCE_DEPRECATION "-DHG_FOLDER=\"$N\"" -Isdl3 -I"$S/include" "$f" -o "$o" & P+=("$o")
done; wait; for o in "${P[@]}"; do [ -f "$o" ] || { echo "NICHT GEBAUT: $o"; exit 1; }; done
clang "${A[@]}" "${MIN[@]}" "${P[@]}" "$LIB" "${FW[@]}" -lz -lm -liconv -o "$O/hgtest-dev"; rm -f "${P[@]}"
cp ../waffen/waffen_rechts.dat "$O/"
# the app
B="$O/$N.app"; rm -rf "$O/${N:?}.app"; mkdir -p "$B/Contents/MacOS" "$B/Contents/Resources"; cp "$O/hgtest-dev" "$B/Contents/MacOS/SuperHiredGuns"; strip -x "$B/Contents/MacOS/SuperHiredGuns"; cp ../waffen/waffen_rechts.dat "$B/Contents/Resources/"
[ ! -f "${HG_ICNS:-mac/app.icns}" ] || cp "${HG_ICNS:-mac/app.icns}" "$B/Contents/Resources/app.icns"
if [ -n "${HG_BUNDLE:-}" ]; then (cd "$HG_BUNDLE" && zip -qr - .) > "$B/Contents/Resources/daten.zip"; fi            # a personal build with the game files inside: NEVER hand it on
cat > "$B/Contents/Info.plist" <<PL
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>CFBundleExecutable</key><string>SuperHiredGuns</string><key>CFBundleIdentifier</key><string>${HG_ID:-org.super7.superhiredguns}</string><key>CFBundleName</key><string>$N</string><key>CFBundleDisplayName</key><string>$N</string>
<key>CFBundlePackageType</key><string>APPL</string><key>CFBundleShortVersionString</key><string>$V</string><key>CFBundleVersion</key><string>$V</string><key>CFBundleIconFile</key><string>app</string>
<key>LSMinimumSystemVersion</key><string>11.0</string><key>LSApplicationCategoryType</key><string>public.app-category.action-games</string><key>NSHighResolutionCapable</key><true/><key>NSSupportsAutomaticGraphicsSwitching</key><true/>
<key>CFBundleLocalizations</key><array><string>de</string><string>en</string></array><key>CFBundleDevelopmentRegion</key><string>en</string>
<key>NSLocalNetworkUsageDescription</key><string>To play together with others in your network</string><key>NSBonjourServices</key><array><string>_superhiredguns._tcp</string></array>
<key>NSBluetoothAlwaysUsageDescription</key><string>Controllers connected by Bluetooth</string>
</dict></plist>
PL
codesign --force -s - "$B" 2>/dev/null; codesign --verify "$B" && echo "gebaut: $B ($(lipo -archs "$B/Contents/MacOS/SuperHiredGuns"))"
