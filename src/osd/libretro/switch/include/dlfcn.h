/* Switch builds: there is no dynamic loader for MAME's own use. The functions
 * (switch_stubs.cpp) fail, so nothing is ever loaded. */
#ifndef MAME_SWITCH_DLFCN_H
#define MAME_SWITCH_DLFCN_H
#ifdef __cplusplus
extern "C" {
#endif
#define RTLD_LAZY 1
#define RTLD_NOW 2
#define RTLD_GLOBAL 0x100
#define RTLD_LOCAL 0
void *dlopen(const char *file, int mode);
void *dlsym(void *handle, const char *name);
int dlclose(void *handle);
char *dlerror(void);
#ifdef __cplusplus
}
#endif
#endif
