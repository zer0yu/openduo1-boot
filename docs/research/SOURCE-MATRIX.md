# Upstream Source Matrix

Acquisition date: 2026-11-23. All clones live read-only under
`references/upstream/` (gitignored); each was cloned with `--depth 1`,
default branch HEAD. SHAs recorded below are the pinned references.

## Pinned clones

| Directory | Repository | Branch | Commit SHA | License (inspected) |
|---|---|---|---|---|
| `mu_andromeda_platforms` | https://github.com/WOA-Project/mu_andromeda_platforms | `main` | `ba1611490866896f0c5267e7babbaa02ea64703e` | BSD-2-Clause (`LICENSE`; sources carry `SPDX-License-Identifier: BSD-2-Clause-Patent`) |
| `SurfaceDuo-Guides` | https://github.com/WOA-Project/SurfaceDuo-Guides | `main` | `e51bfe0cb6caedc74ad7f33da89809bffc07b7de` | No LICENSE file — documentation reference only |
| `SurfaceDuoDualBootKernelImagePatcher` | https://github.com/WOA-Project/SurfaceDuoDualBootKernelImagePatcher | `master` | `8de38e58045d36ce5f873f6895d09a0ecf8af2be` | MIT (`LICENSE.txt`, placeholder author line) |
| `edk2-msm` | https://github.com/edk2-porting/edk2-msm | `master` | `e1952621f419f8db60ed28271264e1b5184c571d` | BSD-style outside `GPLDrivers`; `GPLDrivers` = GPLv2 |
| `simple-init` | https://github.com/BigfootACA/simple-init | `master` | `3d66a6e78d519dd050fbebde4db6c5ac933f9aa4` | LGPLv3 (`LICENSE`) |
| `renegade-project.org` | https://github.com/edk2-porting/renegade-project.org | `master` | `37bc20e9aa84b3741fd7f7911009f9c02ffa4ba4` | No LICENSE file — documentation reference only |
| `nabu-dualboot-img` | https://github.com/rodriguezst/nabu-dualboot-img | `main` | `4ff90833837f7cefab947371a091069109937430` | No LICENSE file — pattern reference only |
| `linuxduobench` | https://github.com/brysonwf/linuxduobench | `main` | `f56c4018f11d3863819ef68892126dec80f9144c` | GPLv2 (`LICENSE`) |
| `Android-Boot-Manager-App` | https://github.com/Android-Boot-Manager/App | `master` | `06c7e0b1a8fdac505d595fb96b11f2dfba338da7` | GPLv3 (`LICENSE`) |
| `OpenABL` | https://github.com/OpenHandheldCollective/OpenABL | `main` | `905d273bc66d5a13f079e99138280fa1351f332b` | GPLv3 (`LICENSE`/`LICENSES.md`) |

## mu_andromeda_platforms pinned submodules

Superproject `ba161149` declares (`.gitmodules`, heads recorded via
`git submodule status`):

| Path | Upstream | Pinned commit |
|---|---|---|
| `MU_BASECORE` | microsoft/mu_basecore (release/202608) | `455c2d2141632b7b3bdb8980d91b0e9ec8f9bc8a` |
| `Common/MU` | microsoft/mu_plus (release/202608) | `b39b64999b34e436a4cd04da7de7db5362b158fe` |
| `Common/MU_OEM_SAMPLE` | microsoft/mu_oem_sample (release/202608) | `8de23f4ae04866a0f4aa8d009f90d232c9bf42b6` |
| `Binaries` | WOA-Project/SurfaceDuoBinaries | `1f458b7914a4b68f787662844bd591b3892303a0` |
| `Platforms/SurfaceDuoACPI` | WOA-Project/SurfaceDuo-ACPI | `ab2751d09da0a75eac8b812b727f2d5e64cec6cf` |
| `Features/DFCI` | microsoft/mu_feature_dfci | `31b7fb4309d03dca133141d7c11eb4990323ce8d` |
| `Features/CONFIG` | microsoft/mu_feature_config | `732a47e28d9d85310d3e966ace571b81f51a1311` |
| `Platforms/OpensslPkg/.../openssl` | openssl/openssl | `f4dc4d58b48d346a8270183f89acf826d459b0ca` |
| `Platforms/MbedTlsPkg/.../mbedtls` | ARMmbed/mbedtls | `e185d7fd85499c8ce5ca2a54f5cf8fe7dbe3f8df` |

Only `Common/MU_OEM_SAMPLE` has been fetched so far (for the boot-menu
audit); the rest are pulled by `PlatformBuild.py` during Phase 3/4.

## Roles and use boundaries (unchanged from index.md §Phase 1)

- `mu_andromeda_platforms` — **P0**: Epsilon Project Mu UEFI + BootShim;
  primary device-specific base. Inspect `Platforms/SurfaceDuo1Pkg`,
  `Platforms/AndromedaPkg`, `Platforms/QcomModulePkg`, `Silicon/QC/Sm8150`.
- `SurfaceDuo-Guides` — **P0**: documented dual-boot and device
  procedures; never copy its persistent-flash steps.
- `SurfaceDuoDualBootKernelImagePatcher` — **P0**: hybrid-boot-image
  construction (patched-kernel shellcode); MIT — reusable.
- `edk2-msm` — **P0**: architecture reference only; Qualcomm EDK2 port,
  not an Epsilon firmware. `GPLDrivers` is GPLv2 — no code copy without
  license plan.
- `simple-init` — **P0**: boot-manager/loader behavior reference;
  LGPLv3 — linking/copying has obligations, treat as reference unless a
  separate-EFI-app path is chosen and relicensing is resolved.
- `renegade-project.org` — **P0**: multiboot config documentation.
- `linuxduobench` — **P0**: proven Duo 1 Linux kernel + ABL boot
  workflow; `make-abl-image.sh` format is the Linux boot-image contract.
- `nabu-dualboot-img` — **P1**: rEFInd/Reboot2Android pattern reference
  only; no license — no code reuse; retained-RAM method must not be
  copied without Epsilon evidence.
- `Android-Boot-Manager-App` — **P1**: optional companion-app
  architecture reference; GPLv3 — design reference only.
- `OpenABL` — **P2**: ABL-level alternative; comparison only, no SM8150
  support listed.
