// license:BSD-3-Clause
//============================================================
//
//  switch_stubs.cpp - the POSIX functions MAME calls that devkitA64's
//  newlib, libnx and libounce don't have (Nintendo Switch and Switch 2
//  builds only; the headers are in switch/include)
//
//============================================================

#if defined(__SWITCH__)

#include <cerrno>
#include <cstdlib>
#include <cstring>

#include <dlfcn.h>
#include <net/if.h>
#include <sys/mman.h>
#include <sys/termios.h>
#include <sys/uio.h>
#include <unistd.h>
#include <signal.h>
#include <stdio.h>

extern "C" {

// No dynamic loader: every library is missing.
void *dlopen(const char *, int) { return nullptr; }
void *dlsym(void *, const char *) { return nullptr; }
int dlclose(void *) { return 0; }
char *dlerror(void) { return const_cast<char *>("dynamic loading is not supported"); }

// Anonymous mappings come from the heap, zeroed as mmap gives them. They stay
// readable and writable whatever mprotect asks for: MAME uses it only to
// commit pages it reserved with PROT_NONE.
void *mmap(void *addr, size_t len, int, int flags, int, off_t)
{
	if (!(flags & MAP_ANONYMOUS) || (flags & MAP_FIXED) || !len)
	{
		errno = (flags & MAP_ANONYMOUS) ? EINVAL : ENODEV;
		return MAP_FAILED;
	}
	size_t const size = (len + 0xfff) & ~size_t(0xfff);
	void *const p = aligned_alloc(0x1000, size);
	if (!p)
	{
		errno = ENOMEM;
		return MAP_FAILED;
	}
	std::memset(p, 0, size);
	return p;
}

int munmap(void *addr, size_t) { std::free(addr); return 0; }
int mprotect(void *, size_t, int) { return 0; }
int msync(void *, size_t, int) { return 0; }

// No terminals.
int tcgetattr(int, struct termios *) { errno = ENOTTY; return -1; }
int tcsetattr(int, int, const struct termios *) { errno = ENOTTY; return -1; }
int tcflush(int, int) { errno = ENOTTY; return -1; }
int cfsetispeed(struct termios *, speed_t) { return 0; }
int cfsetospeed(struct termios *, speed_t) { return 0; }

// libounce declares these but doesn't have them (libnx has them as stubs).
#if defined(__SWITCH2__)
long sysconf(int name)
{
	switch (name)
	{
	case _SC_NPROCESSORS_CONF:
	case _SC_NPROCESSORS_ONLN:
		return 3; // the cores a Switch application gets
	case _SC_PAGESIZE:
		return 4096;
	default:
		errno = EINVAL;
		return -1;
	}
}
FILE *popen(const char *, const char *) { errno = ENOSYS; return nullptr; }
int pclose(FILE *) { errno = ECHILD; return -1; }
int pipe(int *) { errno = ENOSYS; return -1; }
int fchown(int, uid_t, gid_t) { errno = ENOSYS; return -1; }
uid_t geteuid(void) { return 0; }
int pause(void) { errno = EINTR; return -1; }
int pthread_sigmask(int, const sigset_t *, sigset_t *) { return 0; }
#endif

// No network interfaces to name.
unsigned int if_nametoindex(const char *) { return 0; }
char *if_indextoname(unsigned int, char *) { errno = ENXIO; return nullptr; }

ssize_t readv(int, const struct iovec *, int) { errno = ENOSYS; return -1; }
ssize_t writev(int, const struct iovec *, int) { errno = ENOSYS; return -1; }

}

#endif // defined(__SWITCH__)
