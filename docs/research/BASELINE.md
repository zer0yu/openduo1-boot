# Research Baseline --- OpenDuo1 Boot

Research date: 2026-11-20.

## Confirmed findings

### 1. Surface Duo 1 Project Mu UEFI

Primary source: https://github.com/WOA-Project/mu_andromeda_platforms

The repository identifies itself as Project Mu UEFI for Surface Duo
devices. It lists Surface Duo 1 as Epsilon and marks its UEFI port and
Windows bootability as available. Listed support includes UFS 3.1, I2C,
SPI, GPIO, SPMI, TLMM, PMIC/RPM, HID SPI touchscreen, side-band buttons
and framebuffer.

The current README documents Windows 10/11 ARM64 boot. It does **not**
claim Linux Mainline support.

The README says the build requires x86_64 Linux and lists Bash, Python
3.10+, Mono, Git, build-essential, LLVM/ClangPDB, AArch64 cross GCC and
Cargo. Treat this as the initial build contract. Test OrbStack amd64
emulation rather than assuming it works.

### 2. Surface Duo WOA dual boot

Primary source:
https://github.com/WOA-Project/SurfaceDuo-Guides/blob/main/Install/DualBoot.md

The guide uses the Surface Duo 1 UEFI raw FV image `SM8150_EFI.fd`,
original `boot.img`, `SurfaceDuoDualBootKernelImagePatcher`, `mkbootimg`
and `unpack_bootimg.py`.

Its sample image uses Android Boot Image header version 2. The actual
`2022.902.48` boot image must be unpacked and measured; do not copy
sample offsets or command lines.

The guide builds a hybrid image and tests it with `fastboot boot` before
the persistent `fastboot flash boot` step. It warns that Android updates
require rebuilding the hybrid image and that a modified boot image
prevents bootloader relocking until the original is restored.

WOA release notes report that Volume Down opens a UEFI menu with actions
such as Android, Android Recovery and Bootloader. This is a useful base,
not proof that a Linux entry is supported.

### 3. Renegade / SimpleInit

Sources: - https://github.com/edk2-porting/edk2-msm -
https://github.com/BigfootACA/simple-init -
https://github.com/edk2-porting/renegade-project.org/blob/master/en/multiboot.md

`edk2-msm` integrates SimpleInit from `GPLDrivers/Library/SimpleInit`.
Renegade documentation shows entries for Android boot images, Recovery,
EFI applications and Linux Mainline (`Image`, DTB, initrd and command
line). Its Android 12 example was tested on Xiaomi Mix 2S, not Surface
Duo 1.

`edk2-msm` states that code outside `GPLDrivers` is BSD-2-Clause and
`GPLDrivers` is GPLv2. Inspect the exact SimpleInit license and
integration implications before reuse.

### 4. Xiaomi Pad 5 return-to-Android pattern

Source: https://github.com/rodriguezst/nabu-dualboot-img

This project documents rEFInd and a `Reboot2Android.efi` helper. Its
boot-manager mode uses a retained-memory marker during warm reboot. That
mechanism is device-specific. Compare UEFI variables and ESP marker
files first; use retained memory only if Epsilon evidence supports it.

### 5. Qualcomm ABL alternative

Source: https://github.com/OpenHandheldCollective/OpenABL

OpenABL modifies Qualcomm ABL and lists several SoCs, but not SM8150. It
is a comparison reference only. OpenDuo1 should preserve stock ABL and
use the WOA Epsilon UEFI/BootShim path.

## Important unknowns

1.  Can current Project Mu Epsilon UEFI load an arbitrary AArch64 EFI
    application from UFS/FAT?
2.  Can the WOA UEFI menu be extended, or is its menu flow fixed?
3.  Can SimpleInit integrate with Project Mu without replacing major
    firmware components?
4.  Does Epsilon UEFI expose the required Block I/O, Simple File System,
    Graphics Output, input, variable and device-tree protocols?
5.  Can an EFI app load the active A/B Android Boot Image for build
    `2022.902.48`?
6.  Can Linux 6.19 EFI Stub boot with the correct Epsilon DTB, initrd
    and command line?
7.  Does the device have an existing suitable ESP or WOA partition?
    Inspect GPT read-only.
8.  Which one-shot boot-state mechanism works reliably on Epsilon?
9.  What license obligations apply to SimpleInit and code from
    `edk2-msm`?

## Initial architecture hypothesis

``` text
PBL → XBL → ABL
          ↓
Android-format hybrid boot image
(BootShim + SM8150_EFI.fd)
          ↓
Project Mu UEFI (Epsilon)
          ↓
OpenDuo1 Boot Manager
    ├── Android
    ├── OpenDuo1 Linux
    ├── Android Recovery
    └── Bootloader
```

This is a hypothesis, not a verified Linux boot chain.

## Sources

-   Project Mu Epsilon UEFI:
    https://github.com/WOA-Project/mu_andromeda_platforms
-   WOA Surface Duo guides:
    https://github.com/WOA-Project/SurfaceDuo-Guides
-   Surface Duo dual boot guide:
    https://github.com/WOA-Project/SurfaceDuo-Guides/blob/main/Install/DualBoot.md
-   WOA dual boot patcher:
    https://github.com/WOA-Project/SurfaceDuoDualBootKernelImagePatcher
-   Qualcomm EDK2 port: https://github.com/edk2-porting/edk2-msm
-   SimpleInit: https://github.com/BigfootACA/simple-init
-   Renegade multiboot guide:
    https://github.com/edk2-porting/renegade-project.org/blob/master/en/multiboot.md
-   Xiaomi Pad 5 dualboot:
    https://github.com/rodriguezst/nabu-dualboot-img
-   Linux Duo Bench: https://github.com/brysonwf/linuxduobench
-   OpenABL: https://github.com/OpenHandheldCollective/OpenABL
