# AGENTS.md --- OpenDuo1 Boot

Apply `CLAUDE.md` and `index.md`. This repository owns UEFI, BootShim
integration, boot menu and OS loaders only. Keep it separate from
`OpenDuo1` and `linux-sm8150-epsilon`.

Use parent workspace skills when available:
`surface-duo1-mainline-port`, `android-mainline-port`; invoke
`reverse-engineer-anything` only for a concrete undocumented
binary/protocol task.

Keep upstream clones read-only under `references/upstream/`; pin commits
and submodules. Verify licenses before code reuse. SimpleInit is in the
GPLDrivers area of `edk2-msm`.

Target only Surface Duo 1 Epsilon / SM8150. Never use Duo 2/Zeta
firmware, DTB, calibration or device images. WOA Project Mu's Windows
support does not prove Linux EFI handoff.

WOA Project Mu currently documents x86_64 Linux as its build target.
Test OrbStack amd64 emulation; do not assume native Apple Silicon
support.

No persistent device writes before Phase 12 and exact user approval. No
`fastboot flash`, erase, repartition, format, slot change, relock, or
ABL/GPT/VBMeta/DTBO/boot/recovery write. Bootloader unlock erases user
data; verify backups first. Prefer `fastboot boot` for device tests.

Keep Android as default. Preserve Recovery and Bootloader paths.
Host/QEMU tests are not device passes. Do not commit firmware, stock
images, BMR packages, private backups, serials, IMEI or calibration
data.
