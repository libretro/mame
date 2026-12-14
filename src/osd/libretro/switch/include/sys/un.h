/* Switch builds: newlib has no sys/un.h */
#ifndef MAME_SWITCH_SYS_UN_H
#define MAME_SWITCH_SYS_UN_H
#include <sys/socket.h>
#ifndef AF_UNIX
#define AF_UNIX 1
#endif
struct sockaddr_un {
	sa_family_t sun_family;
	char sun_path[108];
};
#endif
