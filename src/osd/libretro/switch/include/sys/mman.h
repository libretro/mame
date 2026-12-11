/* Switch builds: newlib has no mmap. switch_stubs.cpp gives anonymous
 * mappings from the heap (always readable and writable, mprotect only
 * succeeds); file mappings fail. Nothing here is executable: the DRC uses
 * its C backend on the Switch. */
#ifndef MAME_SWITCH_SYS_MMAN_H
#define MAME_SWITCH_SYS_MMAN_H
#include <sys/types.h>
#ifdef __cplusplus
extern "C" {
#endif
#define PROT_NONE 0
#define PROT_READ 1
#define PROT_WRITE 2
#define PROT_EXEC 4
#define MAP_SHARED 0x01
#define MAP_PRIVATE 0x02
#define MAP_FIXED 0x10
#define MAP_ANONYMOUS 0x20
#define MAP_ANON MAP_ANONYMOUS
#define MAP_NORESERVE 0x4000
#define MAP_FAILED ((void *)-1)
#define MS_ASYNC 1
#define MS_SYNC 4
void *mmap(void *addr, size_t len, int prot, int flags, int fd, off_t off);
int munmap(void *addr, size_t len);
int mprotect(void *addr, size_t len, int prot);
int msync(void *addr, size_t len, int flags);
#ifdef __cplusplus
}
#endif
#endif
