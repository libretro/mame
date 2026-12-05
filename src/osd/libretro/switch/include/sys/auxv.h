/* Switch builds: no auxiliary vector; LZMA's CPU feature checks then report
 * no optional features and use the plain C paths. */
#ifndef MAME_SWITCH_SYS_AUXV_H
#define MAME_SWITCH_SYS_AUXV_H
#define AT_HWCAP 16
#define AT_HWCAP2 26
static inline unsigned long getauxval(unsigned long type) { (void)type; return 0; }
#endif
