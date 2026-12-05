/* Switch builds: newlib has no sys/uio.h. struct iovec comes with the socket
 * headers; readv and writev (switch_stubs.cpp) fail. */
#ifndef MAME_SWITCH_SYS_UIO_H
#define MAME_SWITCH_SYS_UIO_H
#include <sys/types.h>
#include <sys/socket.h>
#ifdef __cplusplus
extern "C" {
#endif
ssize_t readv(int fd, const struct iovec *iov, int count);
ssize_t writev(int fd, const struct iovec *iov, int count);
#ifdef __cplusplus
}
#endif
#endif
