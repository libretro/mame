// license:BSD-3-Clause
// Nintendo Switch and Switch 2 builds (devkitA64 newlib): forced into every
// source file by Makefile.libretro.
#ifndef MAME_SWITCH_COMPAT_H
#define MAME_SWITCH_COMPAT_H

#ifndef _GNU_SOURCE
#define _GNU_SOURCE 1
#endif

// newlib's limits.h leaves the long long limits out in C++; Lua needs them.
#include <limits.h>
#ifndef LLONG_MAX
#define LLONG_MAX __LONG_LONG_MAX__
#endif
#ifndef LLONG_MIN
#define LLONG_MIN (-LLONG_MAX - 1LL)
#endif
#ifndef ULLONG_MAX
#define ULLONG_MAX (LLONG_MAX * 2ULL + 1ULL)
#endif

#endif
