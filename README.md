# OpenDuo1 Boot

**English** · [简体中文](README.zh-CN.md)

Boot-management and UEFI integration for the **Microsoft Surface Duo 1**
(Epsilon / SM8150).

> ⚠️ **Safety-critical experimental software.** This repository documents and
> implements code paths that can write boot images. Incorrect use can make a
> device unbootable or destroy user data. Do not flash anything unless you
> understand the rollback path and have a verified stock backup from your own
> device.

## Purpose

The project provides a pre-OS boot menu and boot-image integration that can
start:

- stock Android;
- OpenDuo1 Linux;
- Android Recovery;
- Qualcomm Bootloader/fastboot paths.

The intended production behavior on the current development device is:

- lid open → OpenDuo1 boot menu / Linux path;
- lid closed → stock Android.

## Current status

A V2 hybrid `boot_a` install image was installed and device-verified on
2026-11-24 in the private development environment. The image was written in
fastbootd with explicit operator approval and read back byte-for-byte.

This means the architecture has real device evidence, but it does **not** mean
the project is ready for general users. Binary release images are not currently
published: their provenance, third-party license notices, stock-derived content
boundary and rollback documentation still require release-grade review.

See:

- `state/STATUS.md` — current evidence-backed status;
- `docs/operations/INSTALL.md` — installation boundaries;
- `docs/operations/DEVICE-PREFLIGHT.md` — required preflight;
- `docs/architecture/BOOT-ARCHITECTURE.md` — design;
- `docs/research/BOOT-CHAIN.md` — boot-chain research.

## Build and test

Host-side core tests:

```sh
scripts/run_host_tests.sh
```

Host tests are not device validation. UEFI build integration depends on pinned
upstream sources and toolchains described in the docs. Do not assume Apple
Silicon or arm64 host support; WOA Project Mu documents an x86_64 Linux build
environment.

## Hard device boundaries

- Never write partitions, GPT, slots, vbmeta, dtbo, boot or recovery images
  without an explicit operator decision for that exact operation.
- Prefer RAM boot / non-persistent tests during development.
- Never relock a modified bootloader.
- Never use another device's persist, calibration, modem or identity data.
- Never commit stock images, BMR packages, private backups, serials, IMEI or
  calibration data.

## Repository boundaries

- `openduo1-boot`: UEFI, BootShim integration, boot menu, OS loaders and switching.
- `linux-sm8150-epsilon`: Linux kernel and device support.
- `openduo1`: Debian userspace, rootfs, hardware services and installation docs.
- `openduo1-ui`: duo-wc / duo-shell / settings downstream.

## License

MIT for project-authored work; see `LICENSE` and `LICENSE-DECISION.md`.
Upstream components such as WOA Project Mu, EDK II/edk2-msm, BootShim and
SimpleInit retain their own licenses and notices.
