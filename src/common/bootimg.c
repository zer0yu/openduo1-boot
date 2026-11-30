/*
 * Android boot image parser - see bootimg.h.
 * SPDX-License-Identifier: BSD-2-Clause
 */
#include "bootimg.h"

static uint64_t pages_for(uint32_t bytes, uint32_t page)
{
  return ((uint64_t)bytes + page - 1) / page;
}

static bool is_pow2(uint32_t v)
{
  return v && !(v & (v - 1));
}

obm_status_t obm_bootimg_parse(const void *image, size_t image_size,
                               obm_boot_img_t *out)
{
  const obm_boot_hdr_v0_t *h;
  const obm_boot_hdr_v1_t *h1;
  const obm_boot_hdr_v2_t *h2;
  uint64_t off;
  size_t   hdr_min;

  if (!image || !out || image_size < sizeof(obm_boot_hdr_v0_t))
    return OBM_ERR_PARAM;
  memset(out, 0, sizeof(*out));

  h = (const obm_boot_hdr_v0_t *)image;
  if (memcmp(h->magic, OBM_BOOT_MAGIC, OBM_BOOT_MAGIC_SIZE) != 0)
    return OBM_ERR_BAD_MAGIC;
  if (!is_pow2(h->page_size) || h->page_size > OBM_BOOT_MAX_PAGE ||
      h->page_size < 512)
    return OBM_ERR_UNSUPPORTED;
  if (h->header_version > 2)
    return OBM_ERR_UNSUPPORTED; /* v3/v4 vendor_boot split: later */

  hdr_min = sizeof(obm_boot_hdr_v0_t);
  if (h->header_version >= 1)
    hdr_min += sizeof(obm_boot_hdr_v1_t);
  if (h->header_version >= 2)
    hdr_min += sizeof(obm_boot_hdr_v2_t);
  if (image_size < hdr_min || hdr_min > h->page_size)
    return OBM_ERR_TRUNCATED;

  out->header_version = h->header_version;
  out->page_size      = h->page_size;
  out->header_pages   = 1;
  out->kernel_size    = h->kernel_size;
  out->ramdisk_size   = h->ramdisk_size;
  out->second_size    = h->second_size;
  memcpy(out->cmdline, h->cmdline, OBM_BOOT_ARGS_SIZE);
  memcpy(out->cmdline + OBM_BOOT_ARGS_SIZE, h->extra_cmdline,
         OBM_BOOT_EXTRA_ARGS);
  out->cmdline[sizeof(out->cmdline) - 1] = '\0';
  memcpy(out->name, h->name, OBM_BOOT_NAME_SIZE);
  out->name[OBM_BOOT_NAME_SIZE] = '\0';

  h1 = NULL;
  h2 = NULL;
  if (h->header_version >= 1) {
    h1 = (const obm_boot_hdr_v1_t *)((const uint8_t *)image +
                                     sizeof(obm_boot_hdr_v0_t));
    out->recovery_dtbo_size   = h1->recovery_dtbo_size;
    out->recovery_dtbo_offset = h1->recovery_dtbo_offset;
    if (h1->header_size && h1->header_size != hdr_min)
      return OBM_ERR_PARSE;
  }
  if (h->header_version >= 2) {
    h2 = (const obm_boot_hdr_v2_t *)((const uint8_t *)image +
                                     sizeof(obm_boot_hdr_v0_t) +
                                     sizeof(obm_boot_hdr_v1_t));
    out->dtb_size = h2->dtb_size;
    out->dtb_addr = h2->dtb_addr;
  }

  /* component offsets, page-aligned, fixed order per BootImage.h */
  off = (uint64_t)h->page_size;
  out->kernel_off = off;
  off += pages_for(h->kernel_size, h->page_size) * h->page_size;
  out->ramdisk_off = off;
  off += pages_for(h->ramdisk_size, h->page_size) * h->page_size;
  out->second_off = off;
  off += pages_for(h->second_size, h->page_size) * h->page_size;
  if (h->header_version >= 1) {
    out->dtbo_off = off;
    off += pages_for(h1->recovery_dtbo_size, h->page_size) *
           h->page_size;
  }
  if (h->header_version >= 2) {
    out->dtb_off = off;
    off += pages_for(h2->dtb_size, h->page_size) * h->page_size;
  }
  out->total_size = off;

  if (h->kernel_size == 0)
    return OBM_ERR_EMPTY; /* kernel mandatory (BootImage.h rule 1) */
  if (out->total_size > image_size)
    return OBM_ERR_TRUNCATED;
  return OBM_OK;
}
