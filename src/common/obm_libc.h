/*
 * Minimal libc facade for the OBM core.
 *
 * Host builds get real <string.h>/<stdlib.h>. EDK2 builds (define
 * EDKII_BUILD) get the same names mapped onto BaseLib/BaseMemoryLib —
 * clang's freestanding headers already supply <stdint.h>/<stdbool.h>/
 * <stddef.h>; only string/memory functions differ.
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */
#ifndef OBM_LIBC_H
#define OBM_LIBC_H

#ifdef EDKII_BUILD

#include <Library/BaseLib.h>
#include <Library/BaseMemoryLib.h>

static inline void *obm_memcpy(void *d, const void *s, size_t n)
{ return CopyMem(d, s, n); }
static inline void *obm_memset(void *d, int v, size_t n)
{ return SetMem(d, n, (UINT8)v); }
static inline int obm_memcmp(const void *a, const void *b, size_t n)
{ return (int)CompareMem(a, b, n); }
static inline size_t obm_strlen(const char *s)
{ return AsciiStrLen(s); }
static inline int obm_strcmp(const char *a, const char *b)
{ return (int)AsciiStrCmp(a, b); }
static inline int obm_strncmp(const char *a, const char *b, size_t n)
{ return (int)AsciiStrnCmp(a, b, n); }
static inline char *obm_strchr(const char *s, int c)
{
  /* Mu BaseLib has no AsciiStrChr; ScanMem8 needs a bound. */
  while (*s) { if (*s == (char)c) return (char *)s; s++; }
  return (c == 0) ? (char *)s : NULL;
}
static inline char *obm_strcpy(char *d, const char *s)
{ AsciiStrCpyS(d, (UINTN)-1, s); return d; }
static inline unsigned long obm_strtoul(const char *s, char **e, int b)
{
  (void)e;
  return (unsigned long)((b == 16) ? AsciiStrHexToUintn(s)
                                   : AsciiStrDecimalToUintn(s));
}

/* BaseFdtLib/LibFdtSupport.h (pulled via BootLinux.h) already maps some
   of these names; undef first so this header wins order-agnostically. */
#undef memcpy
#define memcpy   obm_memcpy
#undef memset
#define memset   obm_memset
#undef memcmp
#define memcmp   obm_memcmp
#undef strlen
#define strlen   obm_strlen
#undef strcmp
#define strcmp   obm_strcmp
#undef strncmp
#define strncmp  obm_strncmp
#undef strchr
#define strchr   obm_strchr
#undef strcpy
#define strcpy   obm_strcpy
#undef strtoul
#define strtoul  obm_strtoul

#else /* host */

#include <string.h>
#include <stdlib.h>

#endif /* EDKII_BUILD */
#endif /* OBM_LIBC_H */
