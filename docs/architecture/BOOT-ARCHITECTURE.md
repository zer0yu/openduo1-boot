# Boot Architecture

Detailed evidence: `docs/research/BOOT-CHAIN.md`. Decision record:
`docs/decisions/ADR-0001-BOOT-MANAGER.md`. Loader contracts:
`docs/architecture/LOADER-CONTRACTS.md`.

## Layers

1. **Qualcomm boot chain (unchanged)** — PBL → XBL → ABL. ABL consumes
   an Android boot image v2 (pagesize 4096) from `boot_<slot>` or
   `fastboot boot` RAM.
2. **Shim layer (WOA, reused as-is)** — boot-image kernel slot contains
   `BootShim`/`patchedkernel`; gate GPIO `0x03D79004` (TLMM GPIO 121 =
   lid/hall sensor, device-confirmed) decides
   Android↔UEFI; UEFI payload (`BootConfigShim` + `SM8150_EFI.fd` +
   `UefiPlatEpsilon.cfg`, 3 MiB) copied to `0x9FC00000`, FD entry at
   `0x9FC01000` receives cfg pointer in `x0`.
3. **UEFI (Project Mu + QcomModulePkg)** — SEC/PEI/DXE/BDS. Buttons via
   `QcomButtonDxe`→`MsButtonServices`→SimpleTextInputEx
   (SCAN_UP/DOWN/SUSPEND). Storage = UFS BlockIo + GPT + EnhancedFAT.
   Variables emulated (non-persistent).
4. **BDS policy (mu_oem_sample + AndromedaPkg)** — priority:
   Bootloader Menu (Vol↓+Power, `PcdBootloaderMenuFile`→LinuxLoader
   FFS) → UFP (Vol↑+Power) → AltBoot → FrontPage → HDD→USB→PXE.
5. **Menu layer (today)** — `LinuxLoader` app → forced
   `BootIntoFastboot` → `DisplayFastbootMenu`: Start /
   Restart-bootloader / Recovery / Power off / FFBM / QMMI, driven by
   Vol± navigation + Power select; actions call
   `RebootDevice(reason)` or the dormant `LoadImageAndAuth`+`BootLinux`
   path.
6. **Menu layer (OpenDuo1, ADR-0001 Option A)** — new FFS app
   `OpenDuo1BootManager` reusing BootLib; entries
   `android`(default)/`openduo1`/`recovery`/`bootloader`; config from
   ESP `entries.cfg` when available, compiled-in defaults otherwise.

## Data flow

```
power-on → ABL → boot.img(kernel-shim) → [gate] → UEFI FD
   → BDS priority → OpenDuo1BootManager (Vol↓+Power path or registered option)
   → entry:
      android    → BootLinux(boot_<slot>)          → Android kernel (x0=dtb)
      openduo1   → BootLinux(linux img/partition)  → mainline kernel (x0=dtb)
      recovery   → RebootDevice(RECOVERY_MODE)     → ABL → recovery_<slot>
      bootloader → RebootDevice(FASTBOOT_MODE)     → ABL fastboot
      timeout/err→ android                         → safe default
```

## Resource/contract summary

| Resource | Provider | Notes |
|---|---|---|
| Menu input | MenuKeysDetection | Vol±/Power, 50 ms poll |
| Display | MsDisplayEngine/BootGraphicsLib | 1350×1800 panel |
| Partition I/O | UFSDxe + BlockIo + GPT labels | label-based, no sdX |
| FAT files | EnhancedFatDxe | ESP access TBD on device |
| Variables | emulated (RAM) | no BootNext persistence |
| Android handoff | BootLinux (x0=dtb, post-ExitBootServices) | v2 verified |
| Linux handoff | same path, Android-format image | linuxduobench-proven |
| Return to OS | ResetSystem + reset reason | NORMAL/RECOVERY/FASTBOOT |
| One-shot state | ESP marker (design pending) | needs write policy |
