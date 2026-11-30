/*
 * Android boot image parser (header v0/v1/v2).
 *
 * Mirrors the layout/validation rules of
 * Platforms/QcomModulePkg/Include/Library/BootImage.h and
 * Library/BootLib/BootLinux.c in mu_andromeda_platforms so host tests
 * exercise the same contract the firmware implements.
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */
#ifndef OBM_BOOTIMG_H
#define OBM_BOOTIMG_H

#include "obm.h"

#define OBM_BOOT_MAGIC          "ANDROID!"
#define OBM_BOOT_MAGIC_SIZE     8
#define OBM_BOOT_NAME_SIZE      16
#define OBM_BOOT_ARGS_SIZE      512
#define OBM_BOOT_EXTRA_ARGS     1024
#define OBM_BOOT_MAX_PAGE       4096u
#define OBM_KERNEL64_MAGIC      0x644D5241u /* "ARM\x64" */

/* v0 fixed header (also the common prefix of v1/v2) */
#pragma pack(push, 1)
typedef struct {
  uint8_t  magic[8];
  uint32_t kernel_size;
  uint32_t kernel_addr;
  uint32_t ramdisk_size;
  uint32_t ramdisk_addr;
  uint32_t second_size;
  uint32_t second_addr;
  uint32_t tags_addr;
  uint32_t page_size;
  uint32_t header_version;
  uint32_t os_version;
  uint8_t  name[16];
  uint8_t  cmdline[512];
  uint32_t id[8];
  uint8_t  extra_cmdline[1024];
} obm_boot_hdr_v0_t;

typedef struct {              /* v1 extension, follows v0 header */
  uint32_t recovery_dtbo_size;
  uint64_t recovery_dtbo_offset;
  uint32_t header_size;
} obm_boot_hdr_v1_t;

typedef struct {              /* v2 extension, follows v1 extension */
  uint32_t dtb_size;
  uint64_t dtb_addr;
} obm_boot_hdr_v2_t;
#pragma pack(pop)

/* Parsed view of an image held in memory. */
typedef struct {
  uint32_t header_version;
  uint32_t page_size;
  uint32_t header_pages;      /* always 1 in v0-v2 */
  uint32_t kernel_size;
  uint32_t ramdisk_size;
  uint32_t second_size;
  uint32_t recovery_dtbo_size;
  uint32_t dtb_size;
  uint64_t recovery_dtbo_offset; /* v1+: file offset of dtbo blob */
  uint64_t dtb_addr;             /* v2: physical DTB load address */
  /* byte offsets into the image buffer (0 = absent) */
  uint64_t kernel_off;
  uint64_t ramdisk_off;
  uint64_t second_off;
  uint64_t dtbo_off;
  uint64_t dtb_off;
  uint64_t total_size;
  char     cmdline[OBM_BOOT_ARGS_SIZE + OBM_BOOT_EXTRA_ARGS + 1];
  char     name[OBM_BOOT_NAME_SIZE + 1];
} obm_boot_img_t;

/*
 * Parse and validate an in-memory Android boot image.
 * - hdr/ramdisk sizes are bounds-checked against `image_size`
 * - page_size must be a power of two <= OBM_BOOT_MAX_PAGE
 * - v3/v4 return OBM_ERR_UNSUPPORTED (vendor_boot layout differs;
 *   handled separately when needed)
 */
obm_status_t obm_bootimg_parse(const void *image, size_t image_size,
                               obm_boot_img_t *out);

#endif /* OBM_BOOTIMG_H */
