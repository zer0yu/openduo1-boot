# Epsilon Boot Chain — Source Audit

Scope: Surface Duo 1 (Epsilon, SM8150/SD855), target fingerprint
`surface/duo-att/duo:12/2022.902.48`. Every claim cites a file path in
`references/upstream/` (pins in `SOURCE-MATRIX.md`) or is explicitly
labeled **INFERRED** / **UNVERIFIED**.

Abbreviations used below: `mu_ap` =
`references/upstream/mu_andromeda_platforms`, `patcher` =
`references/upstream/SurfaceDuoDualBootKernelImagePatcher`,
`guides` = `references/upstream/SurfaceDuo-Guides`.

---

## 1. Pre-UEFI chain (PBL → XBL → ABL)

Verified (guides + binary layout):

- Qualcomm boot ROM (PBL) → XBL → ABL. ABL loads an **Android boot
  image v2** (`boot.img`) either from the active `boot_X` slot or from
  RAM under `fastboot boot` — `guides/install/uefi.md`,
  `mu_ap/build_boot_epsilon.sh` uses `mkbootimg --header_version 2
  --pagesize 4096`.
- `boot.img` layout (mkbootimg output, page 4096):
  page 0 header → kernel → ramdisk → second → dtb
  (`--dtb_offset 0x01f00000`). The `--dtb` argument is the stock 4.2 MB
  Android DTB; recovery DTBO is appended on top at `dtb_offset` in
  `build_boot_epsilon.sh` comments.
- The `kernel` slot of `boot.img` does **not** contain a normal Linux
  kernel. It contains a 4 KB shim (`BootShim` or the "patched kernel")
  followed by the UEFI payload.

Open questions (no source available): ABL versioned string,
ABL's own fastboot menu keys, whether ABL of `2022.902.48` accepts
unsigned `fastboot boot` images only when unlocked (expected: yes —
standard Qualcomm behavior, **INFERRED**).

## 2. Kernel-slot shim layer (the ABL→UEFI trampoline)

Two variants exist in `mu_ap`; both live in the boot image's kernel
region and branch into the appended UEFI payload.

### 2a. Direct path — `Loaders/Direct/BootShim.S`

Assembled to 4 KB `BootShim.bin`. Entry code (lines ~50–end):
- Writes an IMM marker (optional), then `ldr x4, =0x9FC00000`,
  `ldr x5, =PAYLOAD_LOAD_ADDR (0x1004)`, `ldr x6, =0x300000` — copies
  up to **3 MiB** from `kernel_base+0x1004` to `0x9FC00000` word-wise.
- `br x4` → executes the copied `BootConfigShim` (first bytes of
  payload).
- `PAYLOAD_LOAD_ADDR = 0x1004` — payload starts right after the 4 KB
  shim (+4 bytes).

### 2b. DualBoot path — `Loaders/DualBoot/SurfaceDuo1/patchedkernel`
+ `patcher/dualbootimagepatcher/src/main.c`

`patchedkernel` = stock Surface kernel `Image` with header patched by
`dualbootimagepatcher`:

- Tool scans header instructions `[0]` and `[4]` for the first B/BL
  (mask `0x7c000000`); if insn[0] is a branch it is replaced by
  `b #+0x40` to the appended shellcode at `kernel+0x40`, and the
  original branch's *retargeted* encoding is stored in insn[1]
  (`main.c` "Patching kernel bootloader region").
- Header fields written at `kernel+0x40` code area: original code size
  is appended at `shellcode_end`; payload 3 MiB region appended
  verbatim.
- Epsilon shellcode (`main.c`, `devicename == Epsilon`):
  `movz x4,#0x9004; movk x4,#0x3d7,lsl#16` → address `0x03D79004`;
  `ldr w5,[x4]; and w5,w5,#1; cbz w5,+0x18` → **GPIO bit0 == 0 →
  jump into the copy loop (UEFI)**; else fall through to
  `b #-0x3c` → back into the stock kernel entry (Android). Then
  `x4=0x9FC00000, x5=kernel+shellcode+0x13c?, x6=0x300000` copy
  (code-commented `0x1004`→payload start), `br x4`.
- Zeta variant uses `0x0F100004` — i.e., **TLMM base + 4 = GPIO 0
  IN_OUT** on SM8350, confirming the register is a TLMM GPIO line.

**UNVERIFIED / likely-inference**: the Epsilon GPIO identity.
`0x03D79004` lies inside SM8150 south-tile TLMM region
(`0x03D00000`+); the release notes/guides say *close the Duo → Windows
(UEFI) boots, open → Android* (`guides/install/uefi.md`,
"BOOT TO UEFI" steps) which points to a hall/fold sensor GPIO — NOT the
volume button. Must be confirmed on device (Phase 6+) before any
UX claims. Volume-key behavior inside UEFI is a separate, confirmed
mechanism (§4).

### 2c. UEFI payload block

`mu_ap/build_appendable_payload_epsilon.sh` + `BootConfig/`:

```
payload (3 MiB, dd'd after shim) =
    BootConfigShim.bin            (4 KiB)
  + SM8150_EFI.fd                 (FD_BASE 0x9FC01000, size 0x2EF000)
  + UefiPlatEpsilon.cfg           (text config, from Binaries/…/uefiplat.cfg)
  + zero padding to 3 MiB
```

`BootConfig/BootConfigShim.S`: `mov x0, =0x9FF00000` (FD base+size →
points at cfg text), `mov x1, =<cfg_size>`, `br 0x9FC01000` → enters the
UEFI FD core. Verified bytes: `d29ff800 d2be9800 … d61f0020` and
branch target `0x9FC01000` (code present in `BootConfigShim.S`).

Memory-map note (`SurfaceDuo1.fdf` FD region vs `UefiPlatEpsilon.cfg`):
UEFI FD occupies `0x9FC00000+` (Cfg `UEFI FD Base Address
0x9FC01000`, region listed at `0x9FC00000`, 4 MiB); kernel load region
starts `0xA0000000`; 6 GiB RAM. Payload copy base `0x9FC00000` ==
FD region start ⇒ shim self-copies into the UEFI region. Verified via
cfg text + `BootShim.S` constants.

## 3. UEFI firmware phase (Project Mu on SM8150)

`mu_ap/Platforms/SurfaceDuo1Pkg/SurfaceDuo1.dsc/.fdf`,
`PlatformBuild.py`:

- EDK2/Mu stack: SEC → PEI → DXE → BDS. FD `SM8150_EFI` =
  PEI FV + DXE FV `FVMAIN`.
- Toolchain: `stuart_*` pytools, `CLANGPDB` (LLVM/ClangPDB 10+;
  `CLANGPDB_AARCH64_PREFIX=aarch64-linux-gnu-`), host x86_64 required
  (README `Building` section); Python 3.10+, dotnet/nuget via wrapper
  scripts (mono removed per README note).
- Key DXE components in FVMAIN (`.fdf` list):
  - `QcomBoardDxe` (SMBIOS + boot services wiring)
  - `QcomButtonDxe` → `MsButtonServices` →
    `gEfiSimpleTextInputExProtocolGuid` keys VOL_UP/VOL_DOWN (+power via
    GpioButtons)
  - `UFSDxe`, `SdccDxe`, storage + `FatPkg/EnhancedFatDxe/Fat.inf`
    (FAT read/write ⇒ ESP possible, **device-probe required**)
  - `VariableRuntimeDxe` with
    `gEfiMdeModulePkgTokenSpaceGuid.PcdEmuVariableNvModeEnable|TRUE`
    ⇒ **emulated, non-persistent variables** (DSC pcd).
  - `LinuxLoader` app (FFS GUID `70154F54-…`) embedded in FVMAIN;
    `PcdBootloaderMenuFile` in `AndromedaPkg.dec` =
    `gSurfaceDuo1FamilyPkgTokenSpaceGuid.PcdConfigBinaries…`? No —
    verified: `.fdf` line `INF Platforms/QcomModulePkg/Application/
    LinuxLoader/LinuxLoader.inf` + `AndromedaPkg.dec` sets
    `gAndromedaPkgTokenSpaceGuid.PcdBootloaderMenuFile` to the
    LinuxLoader FFS GUID → the Mu "Bootloader Menu" boot option runs
    LinuxLoader.

### 3a. BDS priority (mu_oem_sample + Andromeda DeviceBootManagerLib)

`DeviceBootManagerLib.c::DeviceBootManagerPriorityBoot()` order:
1. `IsBootloaderMenuBoot` → boot option "Bootloader Menu"
   (`MsBootOptionsLib` File device path → `PcdBootloaderMenuFile` =
   LinuxLoader FFS). Trigger source:
   `SdBootPolicyLibIsBootloaderMenuBoot()` →
   `PreBootVolumeDownButtonThenPowerButtonCheck` (**Vol-Down held when
   power pressed**).
2. `IsUFPBoot` → UFP menu (`PcdUFPMenuFile` = FrontPage/DFCI UI).
   Trigger: `PreBootVolumeUpButtonThenPowerButtonCheck` (Vol-Up+Power).
3. `IsAltBoot` → alternate order via "Alt Boot" option.
4. `IsSettingsBoot` → FrontPage (also Vol-Down+Power; unreachable in
   practice because BootloaderMenu is checked first — **INFERRED**,
   needs device check).
5. Else normal `BootSequence`: HDD → USB → PXE, plus registered
   options (Windows via ESP `EFI\Microsoft\Boot\bootmgfw.efi`, FFU
   loader on MassOS, Shell).

`BootGraphicsLib` shows battery/boot graphics on panels via
`MsDisplayEngine` (GOP-less region blit engine). Verified in
`mu_oem_sample` + `Silicon/QC/Sm8150` platform code.

## 4. The in-UEFI menu (LinuxLoader → Qualcomm fastboot/menu)

`QcomModulePkg/Application/LinuxLoader/LinuxLoader.c`
`LinuxLoaderEntry()`:

1. `DeviceInfoInit` → unlock state, `DeviceInfo_vb.is_unlocked`
   (DeviceInfo.c reads ABL-passed info/AVB ops — verified fields;
   on unlock → `IsUnlocked()==TRUE`).
2. `EnumeratePartitions()` (PartitionTableUpdate) → GPT scan via
   `EFI_BLOCK_IO_PROTOCOL` / `EFI_PARTITION_INFO_PROTOCOL` —
   UFS-backed.
3. `GetRebootReason()` via `EFI_RESETREASON_PROTOCOL` → ABL reset
   cookie (recovery / fastboot / alarm / dm-verity / charge).
4. `RecoveryInit(&BootInfo)` (`BootLib/Recovery.c`) — reads `misc`
   partition BCB; `boot-recovery` → `BootIntoRecovery=TRUE`.
5. **Hardcoded**: `BOOLEAN BootIntoFastboot = TRUE;` (the Vol-Down
   key check to skip fastboot is commented out — lines ~460-478).
   ⇒ The FFS app always enters `FastbootInitialize()`.

`FastbootMain.c::FastbootInitialize()`: USB fastboot device start
→ `DisplayFastbootMenu()` → `while(1) HandleUsbEvents()` event loop.

`FastbootMenu.c::DisplayFastbootMenu()` (verified):
- Title: Qualcomm fastboot menu. Options: **Start**, **Restart
  bootloader**, **Recovery Mode**, **Power off**, FFBM, QMMI.
- `MenuKeysDetectionInit(MENU_MODE, &PowerKeyFunc)`: 50 ms
  `EVT_TIMER|EVT_NOTIFY_SIGNAL` + `WaitForEvent`; keys via
  SimpleTextInputEx: `SCAN_UP` → previous, `SCAN_DOWN` → next,
  `SCAN_SUSPEND` → PowerKeyFunc → `HandleMenu(&Options[i])`.
- Menu actions (`Menu.h`/`FastbootMenu.c`): Start →
  `RebootDevice(NORMAL_MODE)`; Restart bootloader →
  `RebootDevice(FASTBOOT_MODE)`; Recovery → `RebootDevice(RECOVERY_MODE)`;
  Power off → shutdown. `RebootDevice()` =
  `ShutdownServices.c`: `gRT->ResetSystem(EfiResetCold, …)` carrying
  `STR_RESET_PARAM` reason struct → ABL sees reason cookie. ⇒ Return to
  Android is a plain warm/cold reboot into ABL with NORMAL reason;
  **no retained-RAM magic needed** for menu→OS return.
- `DrawUI.c` draws the menu via `GDisplay`/`MsDisplayEngine` region
  updates on the 1350×1800 panel.

### 4a. The dormant Android/Linux path inside UEFI

`LinuxLoaderLib.c::LoadImageAndAuth(boot|recovery, &BootInfo)` +
`BootLinux.c::BootLinux()` — **dead code in current build**
(`BootIntoFastboot` forced TRUE) but fully implemented:

- `GetImage()` selects `boot_a`/`boot_b` (slot via
  `GetActiveSlot`), `recovery_a/b`, or `charger`/`ffbm` per boot type;
  reads partition through labeled BlockIo
  (`GetBlkIOHandles` → `FindMultiScanPartitions`).
- AVB: `VerifiedBootLoadImage`/`GetAVBVersion()==AVB_LE`; on unlocked
  device `IsUnlocked()` → verification errors tolerated
  (`VerifiedBoot.c` `AllowVerificationError`).
- `BootLinux(&BootInfo)` (BootLinux.c):
  - Parses `boot_img_hdr` v0/v1/**v2** (and v3/v4 vendor-boot paths):
    kernel/ramdisk/second/dtb sizing via page size; v2 DTB at
    `dtb_offset`.
  - Places kernel at `BaseMemory+0x8000`/`KernelLoadAddr`, ramdisk at
    computed region, DTB + DTBO merged (`UpdateDeviceTree`,
    `MergeDtboOverlay`), `UpdateCmdLine` appends
    `androidboot.*` params + `serial`, slot suffix, verity state.
  - `ShutdownUefiBootServices()` then jumps to kernel entry with
    `x0 = FDT pointer` (booti-style handoff, **not** PE/COFF EFI stub).
- So the firmware already contains a **complete Android-boot-image
  loader** runnable in-UEFI — the strongest reuse asset for the
  OpenDuo1 manager.

## 5. One-shot state & variables

- UEFI variables are emulated (§3) ⇒ `BootNext` cannot persist across
  reboots. Candidate one-shot mechanisms ranked by evidence:
  1. **ESP marker file** via EnhancedFatDxe + SimpleFileSystem —
     feasible in source; requires ESP existence (device probe) and an
     approved write policy.
  2. `misc` partition BCB — used by Recovery path already; writing it
     is a partition write → Phase 12 gate.
  3. Retained-RAM marker (nabu pattern) — **do not copy** without
     Epsilon evidence (CLAUDE.md rule).
- `RebootDevice(NORMAL_MODE|RECOVERY_MODE|FASTBOOT_MODE)` provides the
  safe return mechanism (§4) once ABL is back in control.

## 6. Linux (OpenDuo1) handoff options — verified facts

- No `gFdtTableGuid`/FDT config table install found in SurfaceDuo1Pkg/
  Silicon ⇒ stock build does not give an EFI-stub kernel a DT via the
  standard table. Linux handoff must either:
  a) reuse `BootLinux()` with a Linux **Android-format** image (linuxduobench
     proves mainline 6.x boots this way on Duo 1 — v2 header, page
     4096, initrd as ramdisk, `make-abl-image.sh`), or
  b) add a small loader that installs an FDT table / loads PE kernel
     from ESP (needs `LoadImage`/`StartImage` on the Linux kernel —
     **UNVERIFIED** whether stub can run under this firmware).
- linuxduobench pins: kernel `6.19-rc1`, `mkimage`-built boot.img,
  `fastboot --set-active=a` (documented only — **never execute**, A/B
  rule), `fastboot boot` RAM boot, USB-eth initramfs; PS_HOLD reset
  `devmem 0x0c264000 w 0`.

## 7. Existing capabilities vs. OpenDuo1 additions (explicit split)

| Exists today (verified in source) | OpenDuo1 additions needed |
|---|---|
| BDS boot options incl. Bootloader Menu | New menu UI listing Android/Linux/Recovery/Bootloader |
| Vol-Down+Power → LinuxLoader FFS app | Entry schema + selection persistence (one-shot) |
| Qualcomm fastboot menu w/ Vol+Power keys | Linux image discovery (ESP file or linux partition) |
| `BootLinux` Android-image loader (v2/v3) | Default=Android timeout + fallback paths |
| AVB-tolerant unlocked loading | Config file on ESP (`entries.cfg`) |
| FAT filesystem driver | Possibly FDT-table install for stub kernels |
| Reset-reason reboots to ABL | Linux → Android return path definition |
| `fastboot boot` RAM-image workflow | — (device-side, already proven pattern) |

## 8. Physical key/sensor map (verified vs pending)

| Input | Role | Evidence |
|---|---|---|
| Vol-Down held at power-on | BDS → Bootloader Menu (LinuxLoader app) | `MsBootPolicyLib` Vol-Down check; **needs device test** |
| Vol-Up held at power-on | BDS → UFP menu | `MsBootPolicyLib` Vol-Up check |
| Inside menu: Vol Up/Down nav, Power select | `MenuKeysDetection` SCAN_UP/DOWN/SUSPEND | `FastbootMenu.c`, `MenuKeysDetection.c` |
| Hall/fold GPIO `0x03D79004` | kernel-shim Android↔UEFI gate | `patcher main.c` + guide text; **confirmed on device 2026-11-24: TLMM GPIO 121 = lid/hall sensor** (EVIDENCE-LOG) |
| Power off | ShutdownServices + PMIC | `RebootDevice`/shutdown paths |

## 9. Chain diagram

```
PBL → XBL → ABL ─┬─ normal boot: boot_X/boot ram?  ─┐
                 └─ fastboot boot boot.img ────────┘
                      boot.img kernel region:
                        ┌─ shim gate (GPIO 0x03D79004 bit0)
                        │     ├─=1 → stock kernel → Android
                        │     └─=0 → copy payload→0x9FC00000 ─┐
                        │   (Direct BootShim: always copy)    │
                        ▼                                     ▼
                 [BootConfigShim] x0=cfg  →  Project Mu UEFI FD 0x9FC01000
                                                      │
                                 BDS priority: Vol↓+Power → LinuxLoader FFS
                                               Vol↑+Power → UFP
                                               else HDD→USB→PXE (Windows ESP)
                                                      │
                                     LinuxLoader → FastbootInitialize
                                              → DisplayFastbootMenu
                                      ┌────────────────────────────┐
                                      │ Start→Reboot(NORMAL)→Android│
                                      │ Recovery→Reboot(RECOVERY)  │
                                      │ Restart bl→Reboot(FASTBOOT)│
                                      │ (hidden) BootLinux()       │
                                      └────────────────────────────┘
```
