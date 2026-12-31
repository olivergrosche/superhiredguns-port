#!/usr/bin/env bash
# Linux build (x86-64, gcc): linux/build.sh  -> build-linux/SuperHiredGuns (tests: the same program)
#   SDL3=<source of SDL 3.4>   LINUXH=<folder with the headers of X11, ALSA, PulseAudio, udev, D-Bus; thirdparty/linuxbsd_headers of the Godot source has all of them>   ZLIB=<source of zlib>
# No library has to be installed for building; at run time the program looks for those of the system.
set -euo pipefail
cd "$(dirname "$0")/.."; S="${SDL3:-$HOME/dev/sdl3}"; H="${LINUXH:-$HOME/dev/linuxbsd_headers}"; Z="${ZLIB:-$HOME/dev/zlib}"; O=build-linux; mkdir -p "$O/o"; CC="${CC:-gcc}"; J=$(nproc)
OPT=(-O2 -g0 -ffunction-sections -fdata-sections -fno-strict-aliasing -D_GNU_SOURCE -include linux/glibc.h); X=(-Ilinux/x11 -I"$H" -I"$H/udev" -I"$H/dbus" -I"$H/dbus/dbus"); LIB="$O/sdl/libSDL3.a"
if [ ! -f "$LIB" ]; then
  D="$O/sdl"; mkdir -p "$D/o" "$D/inc/SDL3"; echo "SDL3 wird uebersetzt ..."; printf '#define SDL_VENDOR_INFO "static"\n#define SDL_REVISION "SDL-3.4-static"\n' > "$D/inc/SDL3/SDL_revision.h"
  for d in . atomic audio audio/alsa audio/pulseaudio audio/dummy camera camera/dummy core core/linux core/unix cpuinfo dialog dialog/unix dynapi events filesystem filesystem/posix filesystem/unix gpu haptic haptic/linux haptic/hidapi hidapi io io/generic joystick joystick/hidapi joystick/linux \
    joystick/virtual libm loadso/dlopen locale locale/unix main main/generic misc misc/unix power power/linux process process/posix render sensor sensor/dummy stdlib storage storage/generic thread thread/pthread time time/unix timer timer/unix tray tray/dummy video video/dummy video/x11 video/yuv2rgb; do ls "$S/src/$d"/*.c 2>/dev/null; done | sort -u > "$D/files"
  export CC D S; export FL="${OPT[*]} -w -std=gnu11 -fPIC -DSDL_STATIC_LIB -Ilinux/config ${X[*]} -I$D/inc -I$S/include -I$S/src -I$S/src/video/khronos -I$S/src/hidapi/hidapi"
  xargs -P "$J" -n 1 bash -c 'f="$0"; o="$D/o/$(echo "${f#"$S"/src/}" | tr / _ | sed "s/^[._]*//").o"; E=; case "$f" in */SDL_x11window.c) E="-DXLIB_ILLEGAL_ACCESS -Dflags=private16";; esac; $CC -c $FL $E "$f" -o "$o" 2> "$o.txt" || { echo "FEHLER $f"; grep -m4 error "$o.txt"; touch "$D/fehler"; }' < "$D/files"
  [ ! -f "$D/fehler" ] || { rm -f "$D/fehler"; exit 1; }
  rm -f "$D"/o/*.txt; ar rcs "$LIB" "$D"/o/*.o
fi
python3 embed.py
W="-Wall -Wextra -Wno-missing-field-initializers -Wno-sign-compare -Wno-unused-const-variable -Wno-misleading-indentation -Wno-format-truncation -Wno-unused-result"; P=()
for f in src/main.c src/gfx.c src/world.c src/gen.c src/monster.c src/orders.c src/gear.c src/block.c src/front.c src/touch.c src/items.c src/win.c src/sound.c src/data.c src/text.c src/import.c src/start.c src/net.c src/wan.c src/sync.c sdl3/sdl3.c linux/pick.c; do
  o="$O/o/$(basename "$f").o"; $CC -c "${OPT[@]}" -std=gnu11 $W -Isdl3 -I"$S/include" -I"$Z" "$f" -o "$o" & P+=("$o"); done
for f in adler32 compress crc32 deflate inffast inflate inftrees trees uncompr zutil; do o="$O/o/z_$f.o"; $CC -c "${OPT[@]}" -w -DHAVE_UNISTD_H -I"$Z" "$Z/$f.c" -o "$o" & P+=("$o"); done; wait
for o in "${P[@]}"; do [ -f "$o" ] || { echo "NICHT GEBAUT: $o"; exit 1; }; done
$CC -s -Wl,--gc-sections -Wl,-z,noexecstack "${P[@]}" "$LIB" -l:libGL.so.1 -lm -ldl -lpthread -o "$O/SuperHiredGuns"; rm -f "${P[@]}"
cp ../waffen/waffen_rechts.dat "$O/"; echo "gebaut: $O/SuperHiredGuns, braucht glibc $(objdump -T "$O/SuperHiredGuns" | grep -o 'GLIBC_[0-9.]*' | sort -uV | tail -1)"
