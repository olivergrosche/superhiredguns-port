# Third-party software and material

The Windows release contains these libraries unchanged, as DLLs from MSYS2 UCRT64:

* **SDL2 (sdl2-compat 2.32.74) and SDL3 (3.4.20)**, zlib license, https://libsdl.org
* **GNU libiconv 1.19.1** (`libiconv-2.dll`, used by SDL3), GNU LGPL 2.1 or later. Source: https://ftp.gnu.org/pub/gnu/libiconv/libiconv-1.19.1.tar.gz and the MSYS2 package mingw-w64-ucrt-x86_64-libiconv. You may replace the DLL with a build of your own.
* **zlib 1.4**, linked into the program, zlib license, https://zlib.net

The Mac and Linux versions have **SDL 3.4.14** and, for Linux, **zlib 1.3** linked in (zlib license, texts below).

The Android app contains the small `native_app_glue` of the Android NDK (Apache License 2.0, https://www.apache.org/licenses/LICENSE-2.0) and otherwise only uses libraries of the system.
`port/android/sdl/SDL_opengl*.h` are headers of SDL2 (zlib license; notices in the files).

The tests compare the port with the original program in the **Musashi** 68000 emulator (MIT, https://github.com/kstenerud/Musashi). It is not part of this repository or of a release.
The order of the view cells in `tools/frustum.py`, a test tool, was cross-checked with **HGEngine** (MIT, https://github.com/fstasel/HGEngine).

**Gun pictures** (`waffen/waffen_rechts.dat`): the original only has side views. The first-person pictures were made with Google's image model (Gemini) after those side views, then reduced to the palette of the game.

**Hired Guns** is a game by DMA Design, published by Psygnosis in 1993. This project is not connected with its rights holders. It contains none of the game's files.

## SDL3
```
Copyright (C) 1997-2026 Sam Lantinga <slouken@libsdl.org>
  
This software is provided 'as-is', without any express or implied
warranty.  In no event will the authors be held liable for any damages
arising from the use of this software.

Permission is granted to anyone to use this software for any purpose,
including commercial applications, and to alter it and redistribute it
freely, subject to the following restrictions:
  
1. The origin of this software must not be misrepresented; you must not
   claim that you wrote the original software. If you use this software
   in a product, an acknowledgment in the product documentation would be
   appreciated but is not required. 
2. Altered source versions must be plainly marked as such, and must not be
   misrepresented as being the original software.
3. This notice may not be removed or altered from any source distribution.

```

## sdl2-compat
```
Copyright (C) 2026 Sam Lantinga <slouken@libsdl.org>

This software is provided 'as-is', without any express or implied
warranty.  In no event will the authors be held liable for any damages
arising from the use of this software.

Permission is granted to anyone to use this software for any purpose,
including commercial applications, and to alter it and redistribute it
freely, subject to the following restrictions:

1. The origin of this software must not be misrepresented; you must not
   claim that you wrote the original software. If you use this software
   in a product, an acknowledgment in the product documentation would be
   appreciated but is not required. 
2. Altered source versions must be plainly marked as such, and must not be
   misrepresented as being the original software.
3. This notice may not be removed or altered from any source distribution.

```

## zlib
```
Copyright notice:

 (C) 1995-2026 Jean-loup Gailly and Mark Adler

  This software is provided 'as-is', without any express or implied
  warranty.  In no event will the authors be held liable for any damages
  arising from the use of this software.

  Permission is granted to anyone to use this software for any purpose,
  including commercial applications, and to alter it and redistribute it
  freely, subject to the following restrictions:

  1. The origin of this software must not be misrepresented; you must not
     claim that you wrote the original software. If you use this software
     in a product, an acknowledgment in the product documentation would be
     appreciated but is not required.
  2. Altered source versions must be plainly marked as such, and must not be
     misrepresented as being the original software.
  3. This notice may not be removed or altered from any source distribution.

  Jean-loup Gailly        Mark Adler
  jloup@gzip.org          madler@alumni.caltech.edu
```
