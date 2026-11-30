/*
 * OpenDuo1 Boot Manager - shared core types.
 *
 * Portable C (no UEFI/libc file deps): the same code compiles into the
 * host test runner and into the EDK2 application. Only fixed-width
 * types, string.h and malloc-free parsing are used; callers own all
 * buffers.
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */
#ifndef OBM_H
#define OBM_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "obm_libc.h"

typedef enum {
  OBM_OK = 0,
  OBM_ERR_PARAM,          /* bad caller input */
  OBM_ERR_BAD_MAGIC,      /* not an ANDROID! image */
  OBM_ERR_TRUNCATED,      /* buffer smaller than a declared field */
  OBM_ERR_UNSUPPORTED,    /* header version/feature not supported */
  OBM_ERR_OVERFLOW,       /* component layout exceeds buffer/region */
  OBM_ERR_PARSE,          /* config syntax error */
  OBM_ERR_NOT_FOUND,      /* referenced entry/file missing */
  OBM_ERR_EMPTY,          /* no usable entry */
} obm_status_t;

#endif /* OBM_H */
