/*
 * Boot entry schema + INI-style config parser.
 *
 * Format (ESP \EFI\openduo1\entries.cfg):
 *
 *   [menu]
 *   default = android
 *   timeout = 8
 *
 *   [entry]
 *   id       = android
 *   label    = Android 12
 *   enabled  = true
 *   loader   = bootlinux          ; bootlinux | efi | reset
 *   source   = boot_a             ; partition label or ESP path
 *   args     =                    ; loader-specific (e.g. reset reason)
 *   fallback = bootloader         ; id tried when this entry fails
 *   timeout  = 8                  ; seconds; 0 = wait forever
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */
#ifndef OBM_ENTRIES_H
#define OBM_ENTRIES_H

#include "obm.h"

#define OBM_MAX_ENTRIES    16
#define OBM_MAX_ID         32
#define OBM_MAX_LABEL      64
#define OBM_MAX_SOURCE     96
#define OBM_MAX_ARGS       384

typedef enum {
  OBM_LOADER_BOOTLINUX = 0,   /* Android-format image via BootLinux() */
  OBM_LOADER_EFI,             /* LoadImage()/StartImage() of a .efi   */
  OBM_LOADER_RESET,           /* RebootDevice(reason) -> ABL          */
} obm_loader_t;

typedef struct {
  char         id[OBM_MAX_ID];
  char         label[OBM_MAX_LABEL];
  bool         enabled;
  obm_loader_t loader;
  char         source[OBM_MAX_SOURCE];
  char         args[OBM_MAX_ARGS];
  char         fallback[OBM_MAX_ID];
  uint32_t     timeout_s;
} obm_entry_t;

typedef struct {
  obm_entry_t  entries[OBM_MAX_ENTRIES];
  size_t       count;
  char         default_id[OBM_MAX_ID];
  uint32_t     timeout_s;        /* menu auto-select seconds */
} obm_menu_cfg_t;

/* Parse `buf` (need not be NUL-terminated) into cfg. */
obm_status_t obm_entries_parse(const char *buf, size_t len,
                               obm_menu_cfg_t *cfg);

/* Lookup helpers. */
const obm_entry_t *obm_entries_find(const obm_menu_cfg_t *cfg,
                                    const char *id);
const obm_entry_t *obm_entries_default(const obm_menu_cfg_t *cfg);

const char *obm_loader_name(obm_loader_t l);
obm_status_t obm_loader_from_name(const char *s, obm_loader_t *out);

#endif /* OBM_ENTRIES_H */
