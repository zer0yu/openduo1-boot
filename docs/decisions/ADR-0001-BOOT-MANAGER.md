# ADR-0001: Boot manager architecture

- Date: 2026-11-23 (Phase 2 source audit)
- Status: **Proposed — pending baseline build (Phase 4) and device
  validation (Phase 6+)**

## Context

Goal: a pre-OS menu on Surface Duo 1 (Epsilon) offering Android 12
(default), OpenDuo1 Linux, Android Recovery, Qualcomm
Bootloader/Fastboot. Device base is WOA Project Mu Epsilon UEFI +
BootShim/patched-kernel shim. Constraints: no persistent writes before
Phase 12, BSD-compatible licensing preferred, menu keys = Vol±/Power
already implemented in `QcomModulePkg`.

Four options were evaluated against `docs/research/BOOT-CHAIN.md`:

### Option A — Extend the WOA in-UEFI menu

Reuse `QcomModulePkg` `BootLib` (`MenuKeysDetection`, `DrawUI`,
`FastbootMenu` pattern) + `BootLinux` loader. New code lives as an
added FFS application in `FVMAIN` (modelled on `LinuxLoader.inf`),
bound to the existing `PcdBootloaderMenuFile` boot option or a new
`MsBootOptions` entry — minimal patch surface to upstream.

- Pros: keys/display/partition/AVB/reset infra already built and
  sized for the 0x2EF000 FD; Android+Recovery+Fastboot contracts are
  already `BootLinux`/`RebootDevice` calls; smallest delta to a
  working device flow; BSD-2-Clause-compatible codebase.
- Cons: UEFI app dev cycle (build+`fastboot boot` each test);
  menu UI is simple text (fine for MVP); requires patching
  LinuxLoader's forced `BootIntoFastboot=TRUE` or bypassing it.
- License: BSD-2-Clause-Patent sources → no copyleft problem.

### Option B — Integrate/port SimpleInit

- `edk2-msm` vendors it under `GPLDrivers` (GPLv2); standalone repo is
  LGPLv3; 30+ bundled deps (LVGL, busybox, libdrm, edk2-libc…).
- Port cost high (its build is a full CMake OS-on-UEFI stack), license
  obligations heavy for a project that wants permissive core, and its
  maintainers warn it is incomplete. **Rejected for MVP**; remains a
  UX/config reference.

### Option C — Standalone EFI application on ESP

- `EnhancedFatDxe` is compiled in → an ESP-resident `.efi` is
  loadable via `LoadImage` in theory. But: ESP existence on the stock
  Duo 1 GPT is unverified, `LoadImage` on arbitrary AArch64 apps is
  unverified under this build, and a loose file is easier to lose than
  an FFS payload. **Kept as fallback** (works as "extra menu entry"
  delivery if FV integration fails).

### Option D — Small Epsilon-specific manager from scratch

- Duplicates what BootLib already provides (keys, drawing, partition
  I/O, image loading). Higher defect risk, no payoff vs Option A.
  **Rejected.**

## Decision

**Option A (variant A2)**: implement `OpenDuo1BootManager` as a *new*
FFS application inside Project Mu, reusing `QcomModulePkg` BootLib
(MenuKeysDetection + DrawUI for UI, `LoadImageAndAuth`/`BootLinux` for
Android+Linux, `RebootDevice` for Recovery/Bootloader), and register it
as the `PcdBootloaderMenuFile` target (and/or an added `Boot####`
option). The upstream `LinuxLoader` stays in the FV unchanged;
selection between them is a DSC/DEC patch of one GUID.

- Menu entry set: `android` (default), `openduo1`, `recovery`,
  `bootloader` — per `LOADER-CONTRACTS.md`.
- Entry into UEFI keeps the upstream shim gate unchanged initially
  (fold/keys behavior per `BOOT-CHAIN.md` §2b); no key rebinding until
  on-device confirmation.
- Linux path MVP = `bootlinux` loader on an Android-format Linux
  image (linuxduobench-proven); EFI-stub path is a later experiment.

## Fallback chain

1. If FV space or DSC patching blocks Option A → Option C standalone
   `.efi` on ESP (needs ESP existence + LoadImage verification).
2. If in-UEFI Linux handoff proves unreliable → keep menu for
   Android/Recovery/Bootloader only; Linux via documented
   `fastboot boot linux.img` (ABL path) until resolved.
3. If `BootLinux` can't load from a file source → stage the Linux
   image through a dedicated GPT partition (Phase 12 write) or
   ESP-file→memory pseudo-partition shim.

## Consequences / follow-ups

- Phase 4 must build unmodified FV first; Option A lands as a *delta*
  branch on top.
- One-shot "boot Linux once then return to Android" still needs a
  persistence design (ESP marker vs misc BCB vs nothing) — Phase 9.
- License: new code BSD-2-Clause to match Mu; SimpleInit/edk2-msm
  GPLDrivers sources may inform but not be copied.
