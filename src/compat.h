/* compat.h - Turbo C++ 1.01 has no _fmemcpy/_fmemset.
   In the large model every data pointer is far, so the normal functions work. */
#ifndef COMPAT_H
#define COMPAT_H

#include <string.h>
#include <mem.h>

#ifndef __LARGE__
#error Compile with -ml (large memory model)
#endif

#define _fmemcpy memcpy
#define _fmemset memset

#endif