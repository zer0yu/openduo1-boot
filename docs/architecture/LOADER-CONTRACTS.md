# Loader Contracts

Each contract describes what a menu entry hands to the platform and
what it expects back. Status tags: **[V]** verified in source,
**[D]** verified on device (none yet), **[I]** inferred,
**[U]** unknown.

## 1. Entry schema (project-defined)

Every menu entry is described by:

| Field | Meaning |
|---|---|
| `id` | Stable identifier (`android`, `openduo1`, `recovery`, `bootloader`) |
| `label` | Display string |
| `enabled` | Whether the entry is selectable |
| `loader` | One of: `bootlinux` (Android-img via BootLinux), `efi` (LoadImage .efi from ESP), `reset` (RebootDevice reason) |
| `source` | Partition label (`boot_a/b`, `recovery_a/b`) or ESP path (`\EFI\openduo1\…`) |
| `args` | Loader-specific: cmdline override, initrd path, dtb name |
| `fallback` | `id` to run if this entry fails |
| `timeout` | Menu auto-select seconds (default entry = `android`) |

Config file candidate location: ESP `\EFI\openduo1\entries.cfg`.
**Device facts (2026-11-24, parent GPT evidence):**

- No `esp`/`win` partition exists (stock GPT confirmed absent).
- BUT the device was already repartitioned 2026-11-19 by the parent
  project: `userdata` shrunk 104→28 GiB and a **`linux` partition
  (~76 GiB, sda)** was created (sgdisk before/after diff in
  `$OPENDUO1_PRIVATE_EVIDENCE/gpt-dump/repartition-20261120/`).

→ Updated storage plan (Phase 9/12): stage `linux.img` at a **fixed
offset inside the `linux` partition** (raw sectors, no filesystem —
UEFI reads via block I/O; `source = linux:` + offset field), and the
Debian rootfs goes on the same `linux` partition for the kernel to
mount. Kernel-section embedding stays the fallback if raw partition
reads prove awkward (kernel section ≤ ~86.8 MiB before ramdisk at
`0xA4BB6000`). `entries.cfg` can live in a small header region at the
partition's start; compiled-in default remains the no-config path.

## 2. Android entry — `loader: bootlinux`, `source: boot_<slot>`

Contract = `QcomModulePkg` `LoadImageAndAuth` + `BootLinux` (**[V]**):

- Input: Android boot image in `boot_a`/`boot_b` (slot from
  `GetActiveSlot`/bootable-slot logic — **[I]** matches
  `BootableSlot` field in `BootInfo`), header_version **2**, pagesize
  4096 (mkbootimg args in `build_boot_epsilon.sh`).
- Loader reads the whole partition into RAM via
  `EFI_BLOCK_IO_PROTOCOL` label lookup; validates header magic
  `BOOT_MAGIC`/`VENDOR_BOOT_MAGIC`, kernel/ramdisk/dtb sizes and page
  rounding; merges DTBO when present.
- AVB: `AVB_LE` policy; on `IsUnlocked()` devices signature failure is
  tolerated (**[V]** `VerifiedBoot.c`). On locked device → refused.
- Handoff: `ShutdownUefiBootServices`, jump kernel entry,
  `x0` = DTB base, `x1..x3` = 0 — **booti-style**, not EFI stub.
- Cmdline: image cmdline + appended `androidboot.*` (slot, serial,
  verity, hardware ids) — **[V]** `UpdateCmdLine.c`.
- Failure modes (observed code paths): bad magic/size → return error
  status (menu must catch → fallback `bootloader`); partition missing →
  error status; locked+unsigned → verification error.

## 3. OpenDuo1 Linux entry

Two candidate loaders (decision in ADR-0001):

### 3a. `bootlinux` on a Linux Android-image — primary **[V-design]**

Image contract (linuxduobench `tools/linux/abl/make-abl-image.sh` +
`tools/linux/abl-bootimg.py`, proven on this device via ABL
`fastboot boot`):

- `mkbootimg`-format header v2, page size copied from the reference
  stock boot.img (4096).
- `kernel_addr`/`ramdisk_addr`/`second_addr`/`tags_addr`/
  `os_version`/`dtb_addr` copied from the reference image;
  `RAMDISK_ADDR`/`DTB_ADDR` overrides required when the kernel is too
  big (mainline decompresses to ~78 MiB and must not overlap them).

**Reference values — real 2022.902.48-derived image [V-device-adjacent]:**
parsed from WOA `Surface.Duo.1st.Gen.UEFI-v2611.01.Dual.Boot.zip`
(`boot.img`, sha256 `483d2c31af25cd8fd6df115a2e9592cbd731010a43890c4282de4870bc8c4cdb`,
kept at `artifacts/reference/`). Built from stock `2022.902.48`
components + dualboot kernel patch, so header addresses and ramdisk/dtb
match the stock image; the *device's own* `boot.img` still gets
verified at Phase 6 preflight.

| Field | Value |
|---|---|
| header_version / page_size | 2 / 4096 |
| kernel_addr | `0x8000` |
| ramdisk_addr | `0x1000000` |
| second_addr | `0x0` |
| tags_addr | `0x100` |
| os_version | `0x16000178` |
| dtb_addr | `0x1f00000` |
| ramdisk_size | 11,829,324 B |
| dtb_size | 4,229,414 B |
| second / recovery_dtbo | absent |
- Kernel: `Image.gz`, `image_size` field < ~60 MiB (Qualcomm-only
  config; generic defconfig exceeds ABL limits).
- Ramdisk: keep small (~<40 MiB; linuxduobench uses a stage1 initrd
  that loads the real one from the phone).
- DTB requirements for the ABL path: `/memory` node (renamed from
  `memory@`), `qcom,msm-id`/`board-id` props (ABL picks the DTB by
  these), overlay-sink nodes + `__symbols__` for every label the
  board dtbo references, `simple-framebuffer` node removed (ABL
  path has no UEFI fb).
- Layout in file: header | kernel | ramdisk | dtb (no second, no
  recovery_dtbo); sha1 id like mkbootimg.
- For the **UEFI** path the same image works via `BootLinux` (which
  places components by the Kernel region map, not header addrs); the
  ABL path remains the proven fallback.

**ESP staging contract — proven upstream [V-src], implemented:**
`FastbootLib/FastbootCmds.c::CmdBoot` stages a RAM-downloaded image
and `VerifiedBoot.c::LoadBootImageNoAuth` consumes it:

```c
Info.Images[0].ImageBuffer = Buf;   // in-RAM image bytes
Info.Images[0].ImageSize   = Len;
Info.Images[0].Name        = "boot"; // GetImage() looks up literal "boot"
Info.NumLoadedImages       = 1;
Info.MultiSlotBoot         = PartitionHasMultiSlot(L"boot");
Info.HeaderVersion         = hdr->header_version; // v0–v2 only
SetBootDevImage();
Status = LoadImageAndAuth(&Info);    // BootImageLoaded → uses RAM buffer
ResetBootDevImage();
BootLinux(&Info);                    // x0=dtb handoff, no return
```

- `Images[0]` pre-filled ⇒ partition load skipped (verified
  `LoadBootImageNoAuth`); `Name="boot"` ⇒ `GetImage(..,"boot")` hit.
- v3+ needs `vendor_boot` sibling in `Images[]` — out of MVP scope
  (`EFI_UNSUPPORTED` until a v3+ image exists).
- Deliberately skipped vs fastboot path: `ClearUnbootable()` (A/B
  metadata write — violates no-write policy; unneeded since
  `IsABRetryCountUpdateRequired() = FALSE`), MDTP/`IsUnlocked` gate
  (unlocked device + `AVB_LE` tolerant path covers it), `Fastboot*`
  USB teardown.
- `Info.Pname` left empty (same as fastboot path; `GetImage`/`GetFfbm`
  use the literal name, not Pname).
- **DTB requirements resolved [V-src]**: with no `dtbo` image staged,
  `LoadAndValidateDtboImg` → `DtboImgInvalid` → BootLinux takes the
  appended-DTB branch; a single FDT with valid header at the image's
  dtb offset is copied as-is (`"Single appended DTB found"`).
  `qcom,msm-id`/`qcom,board-id` matching (`GetSocDtb`/`GetBoardDtb`)
  only engages for multi-DTB tables or dtbo overlay — NOT needed for a
  plain mainline DTB on the UEFI path (they remain required on the
  direct-ABL path).

**Candidate Linux image — already exists [V-src]:**
parent-workspace `build/artifacts/duo-root-6.19.0-00108.img`
(sha256 `d6e8f0c0c30478850bc15ad33c985c6e5753f755312fb135cfd3a9a23c93e7e6`)
parses as v2/4096 with our parser:
kernel `Image.gz` 17,474,077 B, initrd 15,716,526 B, DTB 122,984 B,
cmdline `rdinit=/init … console=tty0 fbcon=rotate:1`, no
second/recovery_dtbo → fits the ESP `bootlinux` staging contract
as-is (drop at `\EFI\openduo1\linux.img`, `source = esp:...`).

Resolved on device (2026-11-24): Mu `BootLinux` appends
`androidboot.serialno`, `msm_drm.dsi_display0/1`, `androidboot.dtb_idx`
to the cmdline — harmless, Debian boots cleanly with them. The device
GPT has **no ESP**; the production source is `part:boot@0x3C00000` (the
Linux image embedded inside `boot_<active>` at 60 MiB, read via BlockIo,
slot-following). The `mem:` RAM scan remains the debug fallback.

### 3b. `efi` + EFI-stub kernel — experimental **[U]**

- Requires `LoadImage`/`StartImage` on a PE/COFF kernel or a wrapper
  that installs `gFdtTableGuid` + `LINUX_EFI_INITRD_MEDIA_GUID`
  initrd protocol. No FDT config table is installed by stock firmware
  → wrapper must install the DT (loaded from ESP/partition) before
  `StartImage`. Only pursue after 3a works.

## 4. Recovery entry — `loader: reset`, reason `RECOVERY_MODE`

- `RebootDevice(RECOVERY_MODE)` → `ResetSystem(EfiResetCold)` with
  `STR_RESET_PARAM` cookie → ABL boots `recovery_<slot>` (**[V]** path
  in `ShutdownServices.c`/`Recovery.c`; matches stock fastboot-menu
  behavior).
- Alternative in-UEFI: `LoadImageAndAuth(recovery)` + `BootLinux` with
  `BootIntoRecovery=TRUE` — also implemented but slower; reset path is
  the proven route.
- BCB note: `RecoveryInit` *reads* `misc`; the menu must **not** write
  `misc` (partition write → Phase 12). `boot-recovery` BCB left for
  Android to set when it wants recovery — our path uses reset reason
  only. **[I]**

## 5. Bootloader/Fastboot entry — `loader: reset`, reason `FASTBOOT_MODE`

- `RebootDevice(FASTBOOT_MODE)` → ABL fastboot (**[V]**). Also covers
  "Restart bootloader" semantics of stock menu. Host `fastboot`
  commands then work normally (flash/erase still forbidden by safety
  rules).
- `FFBM`/`QMMI` reasons exist in source but are out of scope (factory
  modes — **[I]** not needed).

## 6. UEFI Shell / diagnostics (optional, later)

- `EFI_SHELL` option can be registered via `MsBootOptionsLib` pattern
  if `Shell` app is added to FV — deferred; no requirement.

## 7. Menu-side obligations

- Input: Vol-Up/Down = navigate, Power = select (existing
  `MenuKeysDetection` contract — **[V]**); on-screen timeout → boot
  `android` (default). Do not rebind keys until §8 map verified on
  device.
- On any load error → show status → `fallback` chain ends at
  `bootloader` then `android` — **[design]**.
- No entry may write partitions or variables (variables are emulated
  anyway); ESP marker write for one-shot requires explicit design
  approval (Phase 9).
