/* What SDL3 needs from the headers of Xlib that are not in our small set: only names of things it passes on or looks up by name at run time */
#pragma once
#include <X11/Xlib.h>
typedef struct _xEvent xEvent; typedef struct _xGenericReply xGenericReply; typedef union _xReply xReply;
#include <errno.h>
typedef unsigned char CARD8; typedef unsigned short CARD16; typedef unsigned int CARD32; typedef int INT32; typedef short INT16; typedef signed char INT8;
#define XlibDisplayIOError (1L << 0)                     /* bit of Display.flags, which Xlib.h calls private16: see build.sh */
