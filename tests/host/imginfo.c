/*
 * imginfo - parse a real Android boot image and print the fields the
 * UEFI loader cares about, plus a BootLinux-compatible load plan.
 *
 * Usage: imginfo <file> [--verbose]
 * Exit:  0 = parsed OK, 1 = parse/IO error.
 *
 * Host-only diagnostic; not a device validation tool.
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */
#include <stdio.h>
#include <stdlib.h>

#include "obm.h"
#include "bootimg.h"
#include "loadplan.h"

static const char *status_name(obm_status_t s)
{
  switch (s) {
  case OBM_OK:              return "OK";
  case OBM_ERR_PARAM:       return "PARAM";
  case OBM_ERR_BAD_MAGIC:   return "BAD_MAGIC";
  case OBM_ERR_TRUNCATED:   return "TRUNCATED";
  case OBM_ERR_UNSUPPORTED: return "UNSUPPORTED";
  case OBM_ERR_OVERFLOW:    return "OVERFLOW";
  case OBM_ERR_PARSE:       return "PARSE";
  case OBM_ERR_NOT_FOUND:   return "NOT_FOUND";
  case OBM_ERR_EMPTY:       return "EMPTY";
  }
  return "?";
}

int main(int argc, char **argv)
{
  if (argc < 2) {
    fprintf(stderr, "usage: %s <boot.img>\n", argv[0]);
    return 1;
  }

  FILE *f = fopen(argv[1], "rb");
  if (!f) { perror(argv[1]); return 1; }
  fseek(f, 0, SEEK_END);
  long len = ftell(f);
  fseek(f, 0, SEEK_SET);
  void *buf = malloc((size_t)len);
  if (!buf || fread(buf, 1, (size_t)len, f) != (size_t)len) {
    fprintf(stderr, "read failed\n");
    return 1;
  }
  fclose(f);

  obm_boot_img_t img;
  obm_status_t st = obm_bootimg_parse(buf, (size_t)len, &img);
  printf("file:            %s (%ld bytes)\n", argv[1], len);
  printf("parse:           %s\n", status_name(st));
  if (st != OBM_OK) return 1;

  printf("header_version:  %u\n", img.header_version);
  printf("page_size:       %u\n", img.page_size);
  printf("name:            %s\n", img.name);
  printf("kernel_size:     %u (off 0x%llx)\n", img.kernel_size,
         (unsigned long long)img.kernel_off);
  printf("ramdisk_size:    %u (off 0x%llx)\n", img.ramdisk_size,
         (unsigned long long)img.ramdisk_off);
  printf("second_size:     %u (off 0x%llx)\n", img.second_size,
         (unsigned long long)img.second_off);
  printf("dtb_size:        %u (off 0x%llx, addr 0x%llx)\n", img.dtb_size,
         (unsigned long long)img.dtb_off,
         (unsigned long long)img.dtb_addr);
  printf("rec_dtbo_size:   %u (off 0x%llx)\n", img.recovery_dtbo_size,
         (unsigned long long)img.dtbo_off);
  printf("total_size:      %llu\n", (unsigned long long)img.total_size);
  printf("cmdline:         %s\n", img.cmdline);

  obm_plan_req_t req = {
    .region_base        = OBM_EPSILON_REGION_BASE,
    .region_size        = OBM_EPSILON_REGION_SIZE,
    .page_size          = img.page_size,
    .kernel_32bit       = false,
    .kernel_size        = img.kernel_size,
    .ramdisk_size       = img.ramdisk_size,
    .vendor_ramdisk_size = 0,
  };
  obm_plan_t plan;
  st = obm_loadplan_compute(&req, &plan);
  printf("loadplan:        %s\n", status_name(st));
  if (st == OBM_OK) {
    printf("  kernel  @ 0x%llx\n", (unsigned long long)plan.kernel_load_addr);
    printf("  ramdisk @ 0x%llx\n", (unsigned long long)plan.ramdisk_load_addr);
    printf("  dtb     @ 0x%llx\n", (unsigned long long)plan.dtb_load_addr);
    printf("  headroom  0x%llx\n", (unsigned long long)plan.kernel_headroom);
  }
  free(buf);
  return 0;
}
