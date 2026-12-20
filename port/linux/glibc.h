/* Put before every file: built on a new system, the program still runs on older ones (from glibc 2.34 on: Ubuntu 22.04, Debian 12, SteamOS 3) */
#include <features.h>
#undef __GLIBC_USE_C2X_STRTOL
#define __GLIBC_USE_C2X_STRTOL 0
__asm__(".symver fmod,fmod@GLIBC_2.2.5"); __asm__(".symver fmodf,fmodf@GLIBC_2.2.5"); __asm__(".symver hypotf,hypotf@GLIBC_2.2.5");
