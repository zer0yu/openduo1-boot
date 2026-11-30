/*
 * Load-plan generator - see loadplan.h.
 * SPDX-License-Identifier: BSD-2-Clause
 */
#include "loadplan.h"

static uint64_t round_page(uint64_t v, uint32_t page)
{
  return (v + page - 1) & ~((uint64_t)page - 1);
}

obm_status_t obm_loadplan_compute(const obm_plan_req_t *req,
                                  obm_plan_t *out)
{
  uint64_t rd_span;

  if (!req || !out || req->region_size == 0 ||
      req->page_size == 0 || (req->page_size & (req->page_size - 1)))
    return OBM_ERR_PARAM;
  if (req->kernel_size == 0)
    return OBM_ERR_EMPTY;

  memset(out, 0, sizeof(*out));
  out->kernel_end_addr = req->region_base + req->region_size;
  out->kernel_load_addr = req->region_base +
      (req->kernel_32bit ? OBM_KERNEL32_OFFSET : OBM_KERNEL64_OFFSET);

  rd_span = round_page((uint64_t)req->ramdisk_size +
                       req->vendor_ramdisk_size, req->page_size) +
            req->page_size;
  if (rd_span >= req->region_size)
    return OBM_ERR_OVERFLOW;
  out->ramdisk_load_addr = out->kernel_end_addr - rd_span;

  if ((uint64_t)OBM_DT_RESERVE + req->page_size >=
      out->ramdisk_load_addr)
    return OBM_ERR_OVERFLOW;
  out->dtb_load_addr = out->ramdisk_load_addr -
                       (OBM_DT_RESERVE + req->page_size);

  if (out->dtb_load_addr <= out->kernel_load_addr)
    return OBM_ERR_OVERFLOW; /* BootLinux: EFI_BUFFER_TOO_SMALL */

  out->kernel_headroom = out->dtb_load_addr - out->kernel_load_addr;
  if ((uint64_t)req->kernel_size > out->kernel_headroom)
    return OBM_ERR_OVERFLOW;
  return OBM_OK;
}
