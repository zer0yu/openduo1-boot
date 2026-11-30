/*
 * Linux/Android load-plan generator.
 *
 * Replicates the placement policy of
 * QcomModulePkg/Library/BootLib/BootLinux.c::UpdateBootParams for the
 * Epsilon "Kernel" memory region:
 *
 *   KernelLoadAddr   = region_base + 0x80000 (64-bit) / +0x8000 (32-bit)
 *   KernelEndAddr    = region_base + region_size
 *   RamdiskLoadAddr  = KernelEndAddr - (page_align(ramdisk+vendor_rd)
 *                      + page)
 *   DeviceTreeLoadAddr = RamdiskLoadAddr - (2 MiB + page)
 *   Guard: DeviceTreeLoadAddr must stay above KernelLoadAddr.
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */
#ifndef OBM_LOADPLAN_H
#define OBM_LOADPLAN_H

#include "obm.h"

/* Epsilon defaults (UefiPlatEpsilon.cfg "Kernel" region). */
#define OBM_EPSILON_REGION_BASE   0xA0000000ULL
#define OBM_EPSILON_REGION_SIZE   0x05700000ULL
#define OBM_KERNEL64_OFFSET       0x80000ULL
#define OBM_KERNEL32_OFFSET       0x8000ULL
#define OBM_DT_RESERVE            (2u * 1024 * 1024)
#define OBM_DEFAULT_PAGE          4096u

typedef struct {
  uint64_t region_base;
  uint64_t region_size;
  uint32_t page_size;
  bool     kernel_32bit;
  uint32_t kernel_size;      /* uncompressed size placed at load addr */
  uint32_t ramdisk_size;
  uint32_t vendor_ramdisk_size; /* v3+ only; 0 for v2 images */
} obm_plan_req_t;

typedef struct {
  uint64_t kernel_load_addr;
  uint64_t kernel_end_addr;    /* top of region */
  uint64_t ramdisk_load_addr;
  uint64_t dtb_load_addr;
  uint64_t kernel_headroom;    /* dtb_addr - kernel_load_addr */
} obm_plan_t;

obm_status_t obm_loadplan_compute(const obm_plan_req_t *req,
                                  obm_plan_t *out);

#endif /* OBM_LOADPLAN_H */
