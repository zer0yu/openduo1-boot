# OpenDuo1 Boot --- Project Roadmap

> **Project:** `openduo1-boot`\
> **Target:** Microsoft Surface Duo 1 (Epsilon, Qualcomm SM8150 /
> Snapdragon 855)\
> **Device baseline:** AT&T; Android build `2022.902.48`; incremental
> `202209020048`\
> **Target systems:** existing Android 12, OpenDuo1 Linux (Debian 13
> ARM64 + selected mainline kernel), Android Recovery and Qualcomm
> Bootloader\
> **Status:** Planning baseline; implementation has not started\
> **Research review:** 2026-11-20

This file is the authoritative execution plan. Each phase defines its
goal, approach, deliverables, acceptance criteria, dependencies and stop
conditions. Update `state/STATUS.md` after each meaningful result. A
phase is complete only when its acceptance criteria pass with recorded
evidence.

------------------------------------------------------------------------

## 1. Mission and project boundary

Build a separate, maintainable, open-source boot-management project for
Surface Duo 1. The target experience is a pre-OS menu that can start:

1.  **Android** --- the device's existing Android installation.
2.  **OpenDuo1 Linux** --- Debian 13 ARM64 with the OpenDuo1 mainline
    kernel.
3.  **Android Recovery**.
4.  **Qualcomm Bootloader / Fastboot**.
5.  Optional diagnostics or UEFI shell entries, if useful and safe.

The first release must default to Android. The menu should support
physical volume keys for navigation and the power key for selection, but
only after the Epsilon UEFI input implementation has been inspected and
tested.

This repository owns UEFI integration, BootShim integration, the boot
menu, OS loaders, boot selection state, image builder, tests and
documentation. It does not own the Linux kernel or Debian desktop:

-   `linux-sm8150-epsilon`: kernel, DTS and kernel drivers.
-   `OpenDuo1`: Debian root filesystem, hardware services, desktop and
    applications.
-   `openduo1-boot`: UEFI, BootShim integration, boot manager,
    Android/Linux handoff and system selection.

Do not combine these repositories or move files between them without a
recorded decision.

## 2. Device baseline

  ---------------------------------------------------------------------------------------------------------------------
  Item                    Current value                                                         Evidence/status
  ----------------------- --------------------------------------------------------------------- -----------------------
  Device                  Surface Duo 1                                                         User-confirmed

  Carrier variant         AT&T (`duo-att`)                                                      ADB fingerprint

  Build fingerprint       `surface/duo-att/duo:12/2022.902.48/202209020048:user/release-keys`   ADB output

  Incremental build       `202209020048`                                                        ADB output

  Android release         `12`                                                                  ADB output; query SDK
  property                                                                                      level to distinguish
                                                                                                API 31/32

  SoC                     SM8150 / Snapdragon 855                                               Target platform; verify
                                                                                                live where possible

  OEM Unlocking           Enabled                                                               User-reported; re-check
                                                                                                live state

  Bootloader unlocked     Unknown                                                               Inspect Fastboot state

  USB / Wireless          Enabled                                                               User-reported
  debugging                                                                                     

  Recovery package        `Surface Duo 128 - Android 12 - ATT - 2022.902.48`                    User-reported; inspect
                                                                                                metadata and hash

  Storage layout / spare  Unknown                                                               Inspect read-only
  partitions                                                                                    

  Root status             Unknown                                                               Not required for UEFI
                                                                                                menu MVP
  ---------------------------------------------------------------------------------------------------------------------

The build fingerprint is the evidence for the AT&T variant and current
Android build. Empty properties such as `ro.boot.hardware.sku` do not
invalidate that evidence.

## 3. Architecture baseline: facts, hypotheses and decisions

### 3.1 Verified upstream facts

**WOA Project Mu for Surface Duo**

-   `WOA-Project/mu_andromeda_platforms` is a Project Mu UEFI
    implementation for Surface Duo 1 and Duo 2.
-   Surface Duo 1 is Epsilon. The repository lists Epsilon UEFI port and
    Windows bootability support.
-   The README lists UFS 3.1, I2C, SPI, GPIO, SPMI, TLMM, PMIC/RPM, HID
    SPI touchscreen, side-band buttons and framebuffer support.
-   The current README documents Windows 10/11 ARM64 boot. It does
    **not** claim Linux Mainline support.
-   The current build documentation says x86_64 Linux is required. It
    lists Bash, Python 3.10+, Mono, Git, build-essential, LLVM/ClangPDB
    tools, AArch64 GCC cross tools and Cargo. Do not assume native Apple
    Silicon or an ARM64 Linux container is supported.
-   The Epsilon build flow produces UEFI and BootShim artifacts. Inspect
    scripts and pinned submodules before building.

**WOA Surface Duo dual-boot guide**

-   The guide uses the Epsilon firmware image `SM8150_EFI.fd`, an
    original Surface Duo `boot.img`,
    `SurfaceDuoDualBootKernelImagePatcher`, `mkbootimg` and
    `unpack_bootimg.py`.
-   Its sample stock image uses Android Boot Image header version 2. The
    actual user's `2022.902.48` boot image must be unpacked and
    measured. Never copy sample offsets or command lines.
-   The guide builds a hybrid image and tests it with `fastboot boot`
    before persistent `fastboot flash boot`.
-   It warns that Android updates require rebuilding the hybrid boot
    image and that a modified boot image prevents bootloader relocking
    until the original image is restored.
-   WOA release notes report that Volume Down opens a UEFI menu with
    actions such as Android, Android Recovery and Bootloader. This is a
    starting point, not proof that a Linux entry is already supported.

**Renegade / SimpleInit**

-   `edk2-porting/edk2-msm` integrates SimpleInit from
    `GPLDrivers/Library/SimpleInit`.
-   Renegade documentation shows configuration entries for Android boot
    images, Android Recovery, EFI applications and Linux Mainline
    (`Image`, DTB, initrd and command line).
-   The documented Android 12 example was tested on Xiaomi Mix 2S, not
    Surface Duo 1.
-   SimpleInit is a strong implementation reference. Its direct
    integration into Project Mu Epsilon is unproven.
-   `edk2-msm` states that code outside `GPLDrivers` is BSD-2-Clause
    while `GPLDrivers` is GPLv2. Inspect the exact SimpleInit license
    and integration implications before reuse.

**Other patterns**

-   Xiaomi Pad 5 `nabu-dualboot-img` documents a software boot manager
    with rEFInd and a `Reboot to Android` EFI application. Its
    warm-reset retained-memory marker is device-specific and must not be
    copied without proving equivalent Epsilon behavior.
-   OpenABL modifies Qualcomm ABL directly and lists other SoCs, but not
    SM8150. It is a comparison reference, not the selected
    implementation.
-   Surface Duo Linux projects can provide a known kernel and boot
    workflow, but their exact UEFI handoff must be inspected rather than
    inferred.

### 3.2 Proposed boot chain

The working hypothesis is:

``` text
Qualcomm PBL → XBL → ABL
                    |
                    v
     Android-format hybrid boot image
       (WOA BootShim + Epsilon UEFI)
                    |
                    v
          Project Mu UEFI (Epsilon)
                    |
                    v
          OpenDuo1 Boot Manager
             /      |       \
            /       |        \
       Android    Linux    Recovery
```

This is a design hypothesis to validate against source and a RAM-boot
test. Do not describe it as a proven Linux boot chain.

The intended design reuses the Epsilon-specific WOA UEFI/BootShim. It
does not replace Qualcomm ABL and does not reuse another phone's UEFI
binary.

### 3.3 Boot manager implementation choices

Phase 2 must decide between:

-   **Option A --- Extend the existing WOA UEFI menu.** Prefer this if
    the current menu framework can add a Linux entry and already has
    required UFS/FAT, key input and Android-return functions.
-   **Option B --- Integrate or port SimpleInit.** Prefer this if its
    Android boot-image and Linux loaders can be reused with acceptable
    changes to Project Mu protocols and build files. Review its GPLv2
    license before copying or linking.
-   **Option C --- Launch a standalone `OpenDuo1BootManager.efi`.**
    Prefer this if Project Mu can load a separate EFI application and
    the application can use the firmware's UFS, filesystem, graphics and
    input protocols.
-   **Option D --- Implement a small Epsilon-specific manager inside
    Project Mu.** Use only if the first three options are not practical.

Do not choose based on familiarity. Compare code paths, required
protocols, licensing, build complexity, maintenance cost and
testability. Record the choice and fallback in ADR-0001.

### 3.4 OS loader choices

**Android loader:** inspect the current WOA Android-return
implementation and SimpleInit's `abootimg` path. Determine whether
Android can be chain-loaded from the active A/B boot partition, whether
it needs the stock boot image header v2 parser, and how DTB/DTBO
selection works on this device.

**Linux loader:** evaluate the ARM64 Linux EFI Stub path first. Prove
that Epsilon UEFI can load the kernel, provide the correct device tree
through the expected EFI configuration interface, pass initrd and
command line, and access the root filesystem. If this path fails,
evaluate a dedicated Linux loader or Android boot-image wrapper. Do not
assume Windows EFI boot proves Linux handoff works.

**Recovery and Bootloader:** preserve the existing WOA entries if they
work. Identify the actual recovery partition/boot image and exact
ABL/Fastboot return mechanism from source and device evidence.

### 3.5 Boot selection state

Evaluate in this order:

1.  Standard UEFI variables / `BootNext`, if Project Mu variable
    services are persistent and reliable.
2.  A one-shot marker file on a verified FAT ESP, consumed and removed
    before OS handoff.
3.  A device-specific warm-reset memory marker only if Epsilon behavior
    is demonstrated.

Do not copy the Xiaomi Pad 5 retained-RAM mechanism as a generic
solution. Ensure a stale marker cannot create a reboot loop. An Android
companion app and Root/KernelSU integration are optional later features,
not MVP requirements.

------------------------------------------------------------------------

## 4. Repository layout

Create and maintain this structure. Names can change when source
evidence requires it, but boundaries must remain clear.

``` text
openduo1-boot/
├── CLAUDE.md
├── AGENTS.md
├── README.md
├── GOAL.md
├── index.md
├── LICENSE-DECISION.md
├── .gitignore
├── docs/
│   ├── research/
│   │   ├── BASELINE.md
│   │   ├── SOURCE-MATRIX.md
│   │   ├── BOOT-CHAIN.md
│   │   └── BUILD-ENVIRONMENT.md
│   ├── architecture/
│   │   ├── BOOT-ARCHITECTURE.md
│   │   ├── LOADER-CONTRACTS.md
│   │   └── BOOT-STATE-MACHINE.md
│   ├── decisions/
│   │   └── ADR-0001-BOOT-MANAGER.md
│   └── operations/
│       ├── DEVICE-PREFLIGHT.md
│       ├── RAM-BOOT-TEST.md
│       ├── RECOVERY-AND-ROLLBACK.md
│       └── RELEASE.md
├── references/upstream/       # read-only clones; pin commits
├── src/
│   ├── boot-manager/
│   ├── android-loader/
│   ├── linux-loader/
│   └── common/
├── tests/
│   ├── host/
│   ├── image-fixtures/
│   └── device/
├── scripts/
├── build/                     # generated; ignored
├── artifacts/                 # generated; ignored
└── state/
    ├── STATUS.md
    ├── DECISIONS.md
    ├── RISKS.md
    └── EVIDENCE-LOG.md
```

Keep upstream repositories under `references/upstream/` and do not edit
them. Implement changes in this repository or maintain a documented
patch series. Never commit proprietary firmware, original boot images,
private recovery packages, device backups or calibration partitions.

------------------------------------------------------------------------

## 5. Phase plan

## Phase 0 --- Project bootstrap and scope lock

**Goal**

Create a clean local repository for boot-management work. Keep it
independent from `OpenDuo1` and `linux-sm8150-epsilon`.

**Approach**

-   Inspect the parent workspace and Git state before creating files.
-   Create `openduo1-boot/` only if it does not exist. Preserve any
    existing files.
-   Initialize Git in this directory only. Do not initialize or modify
    the parent workspace.
-   Add project instructions, roadmap, research baseline, source
    register, state files and ignore rules.
-   Record the device baseline and three-repository boundary.
-   Leave the GitHub remote unset. The user decides when and where to
    publish.

**Deliverables**

-   Project skeleton and local Git repository.
-   `README.md`, `CLAUDE.md`, `AGENTS.md`, `index.md`, `GOAL.md`.
-   Initial state and source register.
-   License decision note.

**Acceptance criteria**

-   Repository root is exactly `openduo1-workspace/repositories/openduo1-boot`.
-   Parent workspace files are unchanged.
-   No firmware or device-specific binary is in Git.
-   Initial state and next actions are recorded.

**If/then**

-   If the directory exists, inspect and preserve it; do not recreate
    it.
-   If the parent workspace is a Git repository, do not add this child
    unless the existing structure explicitly requires it.
-   If a skill is missing, report it and continue source-based work; do
    not install global tools.

## Phase 1 --- Upstream source acquisition and provenance

**Goal**

Collect the minimum source set needed to understand Epsilon UEFI and
multi-boot implementations.

**Required repositories**

  ---------------------------------------------------------------------------------------------------------
  Repository                                                            Role
  --------------------------------------------------------------------- -----------------------------------
  https://github.com/WOA-Project/mu_andromeda_platforms                 Primary Epsilon Project Mu UEFI and
                                                                        BootShim

  https://github.com/WOA-Project/SurfaceDuo-Guides                      Surface Duo boot image, dual-boot,
                                                                        recovery and update procedures

  https://github.com/WOA-Project/SurfaceDuoDualBootKernelImagePatcher   Hybrid boot image construction

  https://github.com/edk2-porting/edk2-msm                              Qualcomm EDK2 + SimpleInit
                                                                        integration

  https://github.com/BigfootACA/simple-init                             SimpleInit source and configuration

  https://github.com/edk2-porting/renegade-project.org                  Multiboot documentation and loader
                                                                        configuration

  https://github.com/rodriguezst/nabu-dualboot-img                      rEFInd and Android-return pattern

  https://github.com/brysonwf/linuxduobench                             Surface Duo 1 Linux kernel and
                                                                        known boot/test workflow

  https://github.com/Android-Boot-Manager/App                           Optional system-management
                                                                        architecture reference

  https://github.com/OpenHandheldCollective/OpenABL                     ABL-level alternative; comparison
                                                                        only
  ---------------------------------------------------------------------------------------------------------

**Approach**

-   Clone into `references/upstream/` without modifying upstream
    content.
-   Record remote URL, exact commit SHA, branch/tag, retrieval date and
    license.
-   Inspect recursive submodules only when required; pin each submodule
    commit.
-   Read source, build scripts, release notes, relevant issues and
    history. Do not rely on README summaries alone.
-   Keep binary releases separate from source clones. Do not put
    proprietary firmware or device images in Git.

**Deliverables**

-   `docs/research/SOURCE-MATRIX.md`.
-   Commit-pinned source manifest.
-   License and dependency inventory.

**Acceptance criteria**

-   Every required repository is present or has a recorded access
    blocker.
-   Each source has a commit SHA and license status.
-   WOA Epsilon code is separated from Duo 2/Zeta code.
-   No foreign-device DTB, firmware, boot image or calibration data is
    treated as a Duo 1 input.

## Phase 2 --- Boot-chain source audit and architecture decision

**Goal**

Answer with evidence: extend the WOA UEFI menu, integrate SimpleInit,
launch a separate EFI application, or build a small Epsilon-specific
manager?

**Approach**

Trace the real source and binary flow:

1.  Qualcomm PBL/XBL/ABL handoff.
2.  Android Boot Image v2 parsing and current device boot parameters.
3.  WOA BootShim and hybrid image patcher.
4.  Project Mu Epsilon UEFI entry, default application and menu.
5.  UEFI protocols for UFS, GPT, FAT, graphics, input and variables.
6.  Existing Volume Down menu actions and Android/Recovery/Bootloader
    return path.
7.  SimpleInit integration points, Android `abootimg` loader, Linux
    loader and configuration parser.
8.  Linux EFI Stub handoff requirements for kernel, DTB, initrd and
    command line.

Compare Options A--D in Section 3.3. Check licensing before reuse.
Determine whether SimpleInit can be used as a separate EFI application,
needs EDK2 package integration, or requires a port. Do not assume
Qualcomm EDK2 drivers and Project Mu protocols are interchangeable.

**Deliverables**

-   `docs/research/BOOT-CHAIN.md`.
-   `docs/architecture/BOOT-ARCHITECTURE.md`.
-   `docs/architecture/LOADER-CONTRACTS.md`.
-   `docs/decisions/ADR-0001-BOOT-MANAGER.md` with selected option,
    rejected options, evidence, risks and fallback.
-   Protocol and dependency map.

**Acceptance criteria**

-   Every boot-chain transition has a source citation or is marked as an
    unverified hypothesis.
-   Existing WOA menu capabilities are separated from proposed Linux
    additions.
-   Android and Linux loader contracts are explicit.
-   Selected design has a plausible Epsilon implementation path.
-   Licensing implications are recorded before code reuse.
-   No device partition is written.

**If/then**

-   If the WOA menu can safely add an OS entry, prefer extending it.
-   If SimpleInit can be integrated with acceptable changes and
    licensing, evaluate it as the shared menu/loader.
-   If not, test a standalone EFI app or a small Epsilon-specific
    manager.
-   If no Linux handoff is proven, keep the project in
    research/prototype status. Do not claim dual boot works.

## Phase 3 --- Reproducible build environment

**Goal**

Build Epsilon UEFI and BootShim with a pinned, repeatable toolchain.

**Approach**

-   Inspect the Mac CPU architecture and OrbStack VM/container
    architecture.
-   WOA Project Mu currently documents x86_64 Linux as required. Run
    `uname -m` in the intended build environment.
-   If the environment is ARM64, test an isolated `linux/amd64` OrbStack
    container. Measure whether compiler, Mono, LLVM/ClangPDB, Python,
    Cargo and submodule builds work.
-   If emulation is unreliable or unsupported, use a dedicated x86_64
    Linux VM/host/runner. Do not claim native ARM64 support.
-   Start from upstream dependency versions and scripts. Pin the
    container base by digest and record tool versions.
-   Avoid global macOS dependency changes. Keep build dependencies
    inside the isolated Linux environment.

**Deliverables**

-   `docs/research/BUILD-ENVIRONMENT.md`.
-   Pinned build container/VM definition.
-   Build script and dependency provenance record.

**Acceptance criteria**

-   Architecture and tool versions are recorded.
-   Environment can execute upstream build scripts.
-   A clean build can be repeated from a clean checkout.
-   No generated firmware is flashed.

**If/then**

-   If OrbStack amd64 emulation passes the full build, use it.
-   If it fails due to architecture/toolchain behavior, use x86_64
    Linux.
-   If a dependency is obsolete, document and prove a compatible
    replacement before changing the upstream toolchain.

## Phase 4 --- Unmodified Epsilon UEFI/BootShim baseline

**Goal**

Build and understand upstream Epsilon firmware before changing it.

**Approach**

-   Build Epsilon only; do not build Zeta unless needed for comparison.
-   Produce raw UEFI FV, BootShim and Android-format UEFI/boot image
    using upstream scripts.
-   Compare outputs with published releases when possible.
-   Record hashes, logs, toolchain, source commit and image metadata.
-   Inspect UEFI and BootShim structure. Do not change upstream source.

**Deliverables**

-   Reproducible Epsilon baseline artifacts under ignored `build/` or
    `artifacts/`.
-   Build manifest and SHA-256 file.
-   Evidence updates to `BOOT-CHAIN.md`.

**Acceptance criteria**

-   Clean checkout builds successfully.
-   Epsilon outputs are identified and validated.
-   Build is repeatable or non-reproducible inputs are documented.
-   No Duo 2 artifacts are included.
-   No device write occurs.

## Phase 5 --- Host-side boot manager and loader prototype

**Goal**

Prove menu, parser and loader logic without using the phone.

**Approach**

-   Implement the smallest useful prototype selected in ADR-0001.
-   Menu entries: Android, OpenDuo1 Linux, Android Recovery and
    Bootloader; Android is default.
-   Define an entry schema: ID, label, enabled state, loader type,
    source partition/path, arguments, fallback and timeout.
-   Define input abstraction for Volume Up/Down, Power/Confirm and
    Back/Cancel. Keep physical mapping configurable until proven.
-   Test Android Boot Image v2 parsing with sanitized fixtures derived
    from the matching stock image. Do not commit the original image.
-   Test Linux EFI load-plan generation and DTB/initrd handling.
-   Unit-test selection, invalid entries, missing files, malformed
    images, timeout, default fallback, one-shot target consumption and
    stale marker behavior.
-   Use QEMU/OVMF only for generic UEFI app behavior. It cannot prove
    Epsilon hardware, ABL, UFS or physical-key support.

**Deliverables**

-   Compilable AArch64 UEFI app/module or evidence-backed Project Mu
    patch.
-   Host unit tests and fixtures.
-   Menu and loader interface docs.

**Acceptance criteria**

-   Selected implementation builds for AArch64 UEFI.
-   Host tests cover menu state transitions and malformed inputs.
-   Android v2 parser tests use device-derived metadata without
    publishing the image.
-   Linux loader produces a deterministic load plan.
-   Emulator tests are labelled as host tests, not Duo 1 tests.

## Phase 6 --- Device preflight and non-persistent UEFI RAM boot

**Goal**

Prove Epsilon UEFI and BootShim can run on this exact device without
persistent partition writes.

**Approach**

-   Read product, fingerprint, active slot, bootloader lock state,
    partition map, free storage and current boot image metadata.
-   Back up original active/inactive boot images and required recovery
    information. Hash and verify backups.
-   If locked, explain that unlocking erases user data. Verify backups
    before the user performs the official unlock flow. OEM Unlocking
    does not mean the bootloader is unlocked.
-   Build a test hybrid image from the exact matching `2022.902.48` boot
    image and Epsilon UEFI using the official WOA method.
-   Test with `fastboot boot` only.
-   Verify UEFI display, key input, menu, Android return, Recovery and
    Bootloader entries.
-   Do not use `fastboot flash`, change active slot, relock or write any
    partition.

**Deliverables**

-   `docs/operations/DEVICE-PREFLIGHT.md`.
-   Backup manifest and hashes stored outside Git.
-   `docs/operations/RAM-BOOT-TEST.md` with logs, image hashes and test
    evidence.

**Acceptance criteria**

-   Device returns to Android after RAM-boot test.
-   Original Android installation remains intact.
-   UEFI menu and return paths work on the actual Duo 1.
-   All tests use `fastboot boot`; no partition writes occur.

**If/then**

-   If `fastboot boot` is rejected due to lock state, stop and complete
    backup/unlock gate.
-   If UEFI starts but Android return fails, fix return before Linux
    integration.
-   If display/input is missing, collect logs and inspect upstream
    protocols; do not flash experimental firmware.

## Phase 7 --- Android loader and recovery path

**Goal**

Make Android and Recovery explicit, reliable boot entries.

**Approach**

-   Reuse the existing WOA Android-return path where possible.
-   Determine whether the menu can load the active A/B boot image
    directly or needs a specific Android image loader.
-   Validate Android Boot Image v2, DTB/DTBO and boot arguments against
    the actual firmware.
-   Determine how slot selection and boot-success metadata are
    preserved.
-   Verify Recovery and Fastboot entries against actual partitions and
    WOA menu behavior.
-   Test from RAM-booted UEFI first.

**Deliverables**

-   Android loader or documented reuse path.
-   Recovery and Bootloader entry definitions.
-   Android/Recovery test logs.

**Acceptance criteria**

-   Android boots from menu without changing active slot.
-   Recovery reaches the expected recovery environment.
-   Bootloader entry reaches Fastboot.
-   No Android partition is modified.
-   Failure returns to menu or a known-safe Android path.

## Phase 8 --- Linux EFI handoff proof

**Goal**

Boot a minimal Linux 6.19 kernel from Epsilon UEFI before installing a
full Debian root filesystem.

**Approach**

-   Coordinate with `linux-sm8150-epsilon` and use its current
    known-good kernel artifact.
-   Confirm ARM64 EFI Stub support if direct EFI loading is selected.
-   Validate UEFI `LoadImage`/`StartImage` or the chosen SimpleInit
    Linux loader.
-   Define the exact DTB source and transfer method: EFI Device Tree
    Configuration Table, loader-provided FDT or another proven method.
-   Define initrd and command-line contracts.
-   Start with a minimal initramfs that reports boot progress and
    exposes a safe diagnostic shell/USB network if supported.
-   Use an existing verified test filesystem only after confirming UEFI
    can read it. Do not create or format partitions.
-   If direct EFI Stub handoff fails, evaluate a custom loader or
    Android boot-image wrapper. Record evidence and update ADR.

**Deliverables**

-   Linux loader implementation.
-   Kernel/DTB/initrd manifest.
-   `LINUX-EFI-HANDOFF.md` with boot parameters and logs.

**Acceptance criteria**

-   Exact Duo 1 boots the selected Linux kernel from UEFI.
-   Kernel receives the correct Epsilon DTB and command line.
-   Early boot reaches a defined initramfs/userspace milestone.
-   Android remains bootable.
-   No persistent partition write occurs.

## Phase 9 --- Storage layout and Debian RootFS plan

**Goal**

Design a safe, device-specific ESP and Linux RootFS layout.

**Approach**

-   Inspect GPT and partition names read-only. Confirm A/B partitions,
    `userdata`, any WOA-related partitions and available capacity.
-   Do not assume `esp` or `win` exists.
-   Compare: reuse a suitable existing partition; create dedicated ESP +
    Linux RootFS; or use a verified removable/temporary medium if
    supported.
-   Determine UFS, FAT and ext4 support in UEFI and Linux.
-   Use UUID/PARTUUID for root selection; never depend on unstable
    `/dev/sdX`.
-   Estimate Debian 13 ARM64 size, kernel/initrd space, update space and
    rollback needs.
-   Write a partition and recovery plan. Do not repartition, resize,
    format or mount read-write.

**Deliverables**

-   `STORAGE-LAYOUT.md`.
-   Read-only partition inventory.
-   Space budget and rollback plan.

**Acceptance criteria**

-   Each proposed partition maps to an observed partition or a clearly
    marked new-partition requirement.
-   Plan preserves Android system/vendor/data and recovery requirements.
-   RootFS discovery uses stable identifiers.
-   No GPT or filesystem write occurs.

## Phase 10 --- Boot state, return-to-Android and user switching

**Goal**

Provide deterministic system selection and return paths.

**Approach**

-   Implement one-shot target selection only after the Phase 2 protocol
    audit.
-   Prefer UEFI variable if Epsilon variable services are persistent and
    reliable; otherwise assess an ESP marker file.
-   Consume/clear a one-shot request before OS handoff so a failed boot
    does not create a reboot loop.
-   Define default boot, timeout, invalid-entry fallback and
    boot-attempt behavior.
-   Add Linux `Return to Android` through a privileged service that
    writes the validated one-shot request and reboots.
-   Keep Android companion app optional. Do not add KernelSU/Magisk
    solely for MVP if the UEFI menu supports selection.
-   If an Android app is needed later, specify its privilege model and
    smallest required capability.

**Deliverables**

-   `BOOT-STATE-MACHINE.md`.
-   One-shot selection implementation.
-   Linux return service and tests.
-   Optional Android companion-app design.

**Acceptance criteria**

-   Cold boot displays the menu or uses configured default as specified.
-   Linux can request Android on next boot.
-   One-shot requests are consumed exactly once.
-   Missing/corrupt state falls back to Android.
-   No stale state causes a reboot loop.
-   Android-to-Linux switching works through the menu; Android app is
    not required for MVP.

## Phase 11 --- Reliability, updates and recovery

**Goal**

Prove the boot manager does not make Android or Linux fragile.

**Approach**

-   Test repeated cold boots, warm reboots and each menu entry.
-   Inject missing kernel, missing DTB, malformed config, corrupt
    marker, invalid boot image and failed loader handoff.
-   Define timeout and safe fallback.
-   Document Android OTA impact: WOA says the hybrid boot image must be
    rebuilt after Android updates.
-   Define storage and verification of original/modified boot images.
-   Define Linux kernel updates without changing UEFI.
-   Test Recovery and Bootloader access after failed Linux boot.
-   Check A/B slot effects. Never change slots automatically unless
    proven and documented.

**Deliverables**

-   Failure-injection tests.
-   `RECOVERY-AND-ROLLBACK.md`.
-   Android OTA and Linux update procedures.
-   Reliability report.

**Acceptance criteria**

-   At least 10 successful cold-boot cycles per OS entry and 10 return
    cycles, or explain a smaller test set with evidence.
-   All injected failures lead to a documented safe state.
-   Android OTA procedure is repeatable in a test plan.
-   Recovery/Bootloader remain accessible.
-   No untested automatic slot or boot-chain mutation exists.

## Phase 12 --- Persistent deployment gate

**Goal**

Prepare and, only after explicit user approval, install the tested boot
manager.

**Approach**

-   Produce a device-specific plan with exact image hash, target
    partition, slot, write method, expected result and rollback command.
-   Reconfirm original boot images, BMR package, partition map, active
    slot, bootloader state and recovery access.
-   Prefer the smallest persistent change. Do not replace ABL.
-   Do not write GPT, VBMeta, DTBO or unrelated partitions.
-   If ESP/Linux partition creation is required, treat repartitioning as
    a separate high-risk operation with its own backup, exact geometry
    and approval. Do not combine it with boot-image installation.
-   Ask the user to approve the exact persistent write before running
    it.
-   After approval, write only the specified target. Verify
    read-back/hash where possible and test Android immediately.
-   Never relock the bootloader while modified boot images remain
    installed.

**Deliverables**

-   Approved deployment plan.
-   Exact image and backup hashes.
-   Install and rollback logs.

**Acceptance criteria**

-   User approved the exact operation.
-   Original boot image and recovery data are verified.
-   Only the approved partition/slot changed.
-   Android, Linux, Recovery and Bootloader paths pass after install.
-   Rollback is tested or its limits are explicit.

**Stop conditions**

-   If no reliable recovery path exists, do not perform persistent
    installation.
-   If the operation requires ABL/GPT/VBMeta changes, stop for a
    separate design review and approval.
-   If backup hashes or slot mapping are uncertain, do not write.

## Phase 13 --- Open-source release and maintenance

**Goal**

Publish a reproducible and maintainable OpenDuo1 boot project.

**Approach**

-   Complete license review for original code, SimpleInit, Project Mu,
    EDK2, WOA tools and dependencies.
-   Keep upstream notices and SPDX identifiers.
-   Choose a compatible project license only after review. Do not copy
    GPLv2 code into a BSD-only component without resolving obligations.
-   Add CI for host tests and cross-builds where runner architecture
    permits.
-   Document supported firmware build, device variant, bootloader state,
    install, updates, rollback and known limits.
-   Keep private firmware, boot images, BMR package, serial/IMEI,
    calibration data and device backups out of public releases.
-   Do not publish unverified binaries as stable.

**Deliverables**

-   Public-ready repository.
-   License and third-party notices.
-   Build and install docs.
-   CI and release checklist.

**Acceptance criteria**

-   Clean environment reproduces the documented build.
-   Source and binary licensing is resolved.
-   Device support claims have test evidence.
-   Install and rollback docs are complete.
-   No private or proprietary device artifacts are committed.

------------------------------------------------------------------------

## 6. Cross-phase engineering rules

### 6.1 Device-write policy

Research, cloning, builds, host tests, image parsing and RAM-boot tests
must not write persistent device partitions.

The following actions are out of scope until Phase 12 and exact user
approval:

-   `fastboot flash`
-   `fastboot erase`
-   `fastboot set_active`
-   `fastboot flashing lock`
-   `fastboot oem lock`
-   `adb sideload`
-   GPT edits, partition resize/create/delete
-   `mkfs`, format or destructive mount operations
-   Any ABL, XBL, PBL, GPT, VBMeta, DTBO, boot or recovery write

`fastboot boot` is the preferred temporary test method, but it still
requires correct image construction and an unlocked/compatible
bootloader. Record the image hash before each test.

### 6.2 Evidence quality

Label important claims as: - **Verified upstream:** directly supported
by source or official project documentation. - **Verified on device:**
observed on this exact Surface Duo 1. - **Inferred:** plausible but not
proven. - **Unknown:** evidence is missing.

Never turn a feature on another phone into a Duo 1 capability claim.

### 6.3 Source and license hygiene

-   Upstream clones are read-only.
-   Record commit and submodule SHAs.
-   Keep patches in this repository with source attribution.
-   Review licenses before copying code. SimpleInit is located under
    `GPLDrivers/Library/SimpleInit` in `edk2-msm`; inspect the exact
    license and integration boundary.
-   Do not commit proprietary firmware, original Android images, private
    recovery packages or device calibration data.

### 6.4 Build environment

-   WOA Project Mu currently documents x86_64 Linux as required.
-   OrbStack `linux/amd64` emulation is a test candidate, not an assumed
    supported environment.
-   If it fails, use a pinned x86_64 Linux VM/host.
-   Keep the build environment isolated. Do not install legacy
    toolchains globally on macOS.
-   Pin source commit, base image digest and tool versions.

### 6.5 Skills

-   Load the parent workspace's `surface-duo1-mainline-port` and
    `android-mainline-port` skills when available.
-   Use `reverse-engineer-anything` only for a concrete proprietary
    binary, undocumented protocol or firmware behavior question.
-   Do not invoke reverse engineering for routine source review, builds
    or standard UEFI development.
-   Skills provide methodology; source and test evidence remain
    authoritative.

------------------------------------------------------------------------

## 7. Required state tracking

Update these files throughout the project:

-   `state/STATUS.md` --- current phase, completed criteria, blockers
    and next action.
-   `state/DECISIONS.md` --- decisions and links to ADRs.
-   `state/RISKS.md` --- risk, likelihood, impact, mitigation and owner.
-   `state/EVIDENCE-LOG.md` --- claim, source, commit/hash, test type
    and result.

Each phase completion record must include:

``` text
Phase:
Goal:
Changes:
Source commits:
Build environment:
Tests:
Evidence:
Acceptance criteria:
Open risks:
Next phase:
```

## 8. Initial execution order

Start with Phase 0 and Phase 1. Continue into Phase 2 as soon as
relevant source is available. Phase 3 can run in parallel with source
review. Do not wait for device unlock to complete source analysis or
host builds.

The first major decision gate is **ADR-0001**. The first device
milestone is a successful **non-persistent Epsilon UEFI RAM boot**. The
first Linux milestone is a **Mainline kernel reaching a defined
initramfs/userspace milestone through the selected UEFI loader**. The
first product milestone is a **menu that can boot Android and Linux and
return safely to Android**.

Do not advance to persistent installation merely because a UEFI image
builds or a single Linux boot succeeds.
