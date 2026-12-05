/* Switch builds: the BSD socket headers of libnx and libounce lack a few
 * things asio (MAME's HTTP and network output) names. This header is the
 * last one asio's socket_types.hpp takes from them, so the rest is added
 * here: interface name lookups that find nothing (switch_stubs.cpp), IPv6
 * multicast requests, and errno and sigaction values newlib leaves out. */
#ifndef MAME_SWITCH_NET_IF_H
#define MAME_SWITCH_NET_IF_H
#include_next <net/if.h>
#include <netinet/in.h>
#include <errno.h>
#include <signal.h>
#ifdef __cplusplus
extern "C" {
#endif
unsigned int if_nametoindex(const char *name);
char *if_indextoname(unsigned int index, char *name);
#ifdef __cplusplus
}
#endif
struct ipv6_mreq {
	struct in6_addr ipv6mr_multiaddr;
	unsigned int ipv6mr_interface;
};
#ifndef ESHUTDOWN
#define ESHUTDOWN 110
#endif
#ifndef SA_RESTART
#define SA_RESTART 0x10000000
#endif
#ifndef SA_NOCLDWAIT
#define SA_NOCLDWAIT 0x00000002
#endif
#endif
