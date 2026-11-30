# GOAL --- OpenDuo1 UEFI Boot Manager

Work only in: `<this repository>`

Read `CLAUDE.md`, `index.md` and `docs/research/BASELINE.md`. `index.md`
is the phase plan. Execute phases in order, but continue independent
work when a device task is blocked. Do not stop after planning: inspect
source, build, test and record evidence.

## Outcome

Create an open-source boot manager for Surface Duo 1 (Epsilon / SM8150).
Target menu: existing Android 12, OpenDuo1 Linux (Debian 13 ARM64 +
selected mainline kernel), Android Recovery and Qualcomm Bootloader. Use
WOA Project Mu Epsilon UEFI/BootShim as the device-specific base.
Evaluate SimpleInit and other managers as references; do not assume
direct integration works.

## Required work

-   Create this local project and Git repository. Do not change the
    parent workspace or publish a remote.
-   Clone and pin sources listed in `index.md`; keep upstream clones
    read-only in `references/upstream/`.
-   Trace the real Epsilon boot chain. Inspect source, build scripts,
    licenses, Android boot-image handling, UEFI menu/input, UFS access
    and Linux handoff.
-   Decide with evidence whether to extend the WOA menu, integrate/port
    SimpleInit, launch a separate EFI app or build an Epsilon-specific
    manager. Record fallback.
-   Build in isolated x86_64 Linux. WOA Project Mu currently documents
    x86_64 Linux as required. Test OrbStack amd64 emulation; if
    unreliable, use an x86_64 Linux builder. Do not assume native Apple
    Silicon is supported.
-   Build unmodified Epsilon UEFI/BootShim before modifying code.
-   Implement and test menu/loaders in stages. Validate Android Boot
    Image v2 against the actual `2022.902.48` image. Prove Linux EFI
    Stub/DTB/initrd handoff on Epsilon.
-   Design one-shot selection and Linux-to-Android return. Validate UEFI
    variables first; otherwise assess an ESP marker. Do not copy
    Xiaomi's retained-RAM method without Epsilon evidence.
-   Keep Android as default. Include Recovery and Bootloader. Confirm
    physical key mapping before binding volume/power keys.

## Device and safety invariants

Target fingerprint:
`surface/duo-att/duo:12/2022.902.48/202209020048:user/release-keys`. OEM
Unlocking is user-reported enabled; bootloader unlock state is unknown.
Unlocking erases user data. Verify backups before asking the user to
unlock.

No persistent partition writes during research, builds or RAM-boot
phases. No `fastboot flash`, erase, format, repartition, slot change,
relock or ABL/GPT/VBMeta/DTBO/boot/recovery write before Phase 12 and
exact user approval. Prefer `fastboot boot`. Never use another device's
calibration or identity partitions.

## Working rules

Use parent workspace Surface Duo and Android Mainline skills when
available. Use REA only for a concrete undocumented binary/protocol
question. Track commits, tools, build outputs, tests, assumptions, risks
and decisions in `state/`. Separate facts from hypotheses. Review
licenses before code reuse; SimpleInit is in the GPLDrivers area of
edk2-msm. Never commit firmware, stock images, private backups, serials,
IMEI or proprietary device data.

## Completion

Pass each phase's acceptance criteria with evidence. Final output needs
a reproducible build, documented Epsilon boot flow, tested Android/Linux
entries, return/recovery paths, install/rollback guide and license
audit. Host/QEMU tests are not device passes. Mark blocked hardware
tests with evidence.
