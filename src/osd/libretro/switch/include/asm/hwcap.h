/* Switch builds: the AArch64 HWCAP bits LZMA tests (always clear, see
 * sys/auxv.h). */
#ifndef MAME_SWITCH_ASM_HWCAP_H
#define MAME_SWITCH_ASM_HWCAP_H
#define HWCAP_ASIMD (1 << 1)
#define HWCAP_AES (1 << 3)
#define HWCAP_SHA1 (1 << 5)
#define HWCAP_SHA2 (1 << 6)
#define HWCAP_CRC32 (1 << 7)
#endif
