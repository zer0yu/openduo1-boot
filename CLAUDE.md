# CLAUDE.md --- OpenDuo1 Boot

This repository owns the Surface Duo 1 UEFI boot manager and OS handoff
only.

## Source of truth

-   Follow `index.md` as the phase roadmap.
-   Follow `GOAL.md` as the current execution request.
-   Track progress in `state/STATUS.md`, `state/DECISIONS.md`,
    `state/RISKS.md` and `state/EVIDENCE-LOG.md`.
-   Keep this repository separate from parent projects `OpenDuo1` and
    `linux-sm8150-epsilon`.

## Required skills

Inspect the parent workspace for `surface-duo1-mainline-port`,
`android-mainline-port` and `reverse-engineer-anything`. Load the
relevant skill before its task. Use REA only for a concrete proprietary
binary, undocumented protocol or firmware behavior question. If a skill
is absent, report the gap; do not install global tools.

## Source discipline

-   Clone upstream sources under `references/upstream/`; keep them
    read-only.
-   Pin commits and submodule SHAs.
-   Separate verified upstream facts, on-device evidence, inference and
    unknowns.
-   Review licenses before copying/linking code. SimpleInit is in
    `GPLDrivers/Library/SimpleInit` in `edk2-msm`.
-   Never use Duo 2/Zeta firmware, DTB, calibration or device images as
    Duo 1 inputs.

## Device boundary

-   Target: Surface Duo 1 Epsilon / SM8150, AT&T build `2022.902.48`.
-   OEM Unlocking is user-reported enabled; bootloader unlock state is
    unknown.
-   Bootloader unlock erases user data. Verify backups before asking the
    user to unlock.
-   Prefer `fastboot boot` for first device tests.
-   No persistent device writes before Phase 12 and exact user approval.
    This includes boot, recovery, ABL, GPT, VBMeta, DTBO, slot state and
    filesystem changes.
-   Never relock a modified bootloader or write another device's
    calibration/identity partitions.

## Build boundary

WOA Project Mu currently documents an x86_64 Linux build requirement.
Test OrbStack amd64 emulation; do not assume native Apple Silicon or
ARM64 Linux is supported. Keep legacy toolchains isolated from macOS.

## Implementation rules

-   Prefer existing Epsilon Project Mu UEFI/BootShim as the
    device-specific base.
-   Do not assume Windows boot support proves Linux EFI handoff.
-   Evaluate extending the WOA menu, integrating/porting SimpleInit, a
    separate EFI app and a small Epsilon-specific manager. Record the
    choice in ADR-0001.
-   Do not copy Xiaomi's retained-RAM reboot marker without proving it
    on Epsilon.
-   Keep Android as default. Preserve Recovery and Bootloader access.
-   Host/QEMU tests are not device validation.
-   Never commit stock images, BMR packages, private backups, serials,
    IMEI or calibration data.

Work outcome-first. Continue independent work when a device step is
blocked. Ask the user only for physical actions or approval of a
specific irreversible operation.
