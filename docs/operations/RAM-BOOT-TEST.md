# RAM-Boot Test — Phase 6 (`fastboot boot`, no writes)

Runs the integrated UEFI+boot-manager image **entirely in RAM**.
Nothing is flashed: after the test the device reboots normally into
the installed Android. Gate: `DEVICE-PREFLIGHT.md` checklist passed,
`unlocked: yes`, active-slot boot image backed up.

## Artifacts (built + hashed, `artifacts/integrated/`)

| File | Use |
|---|---|
| `uefi_nosb.img` | **Primary test image** — BootShim-direct UEFI, SecureBoot-off payload (unlocked device) |
| `uefi.img` | Variant with SecureBoot-on payload — only if nosb rejected |
| `boot.img`/`boot_nosb.img` | DualBoot form (patched kernel + appended payload) — later phase, needs stock-kernel gate context |

**Spliced real-firmware images** (`artifacts/test-images/`, built
2026-11-23): WOA v2611.01 DualBoot image (real `2022.902.48`
kernel/ramdisk/DTB) with the 3 MiB kernel-section payload replaced by
our integrated build — verified: payload region = last 3 MiB of kernel
section, `BootConfigShim`+FD+64 KiB cfg; FD at `+0x1000`, `_FVH` sig
checked.

| File | sha256 | Use |
|---|---|---|
| `odm-dualboot-2022.902.48-nosb.img` | `37e471cc0a73e7ddeb32f1f2fb37294d5f0ee5e835f1f95e8888a2e006024d55` | hybrid — real 2022.902.48 Android side + our UEFI/menu; patched-kernel gate (posture/hinge) |
| `odm-dualboot-2022.902.48.img` | `c361f16afb2c9d3ce25dd3aa26f92b3a7f8b656eeb76e2fbc9bf47adccd68399` | Same with `SecureBootEnabled = 1` payload (round-1 build) |
| `odm-uefi-linux-nosb.img` | `fe633b87f7032ea8ca969a53a3260141929b08c5314c9a364708652b5662edd5` | **Round-2 primary** — BootShim-direct UEFI + `linux.img` embedded at kernel-section +0x400000 (RAM `0xA0480000`); menu Linux entry reads it via `mem:` source |

### Round-1 device results (2026-11-24)

- `uefi_nosb.img` + Vol-Down hold → **menu renders + navigates** ✓
- Linux entry → `esp:` source absent (no ESP on device) → fallback
  chain → stock recovery "no command" — chain worked as designed
- Root cause found in source: **no VB-protocol producer in FV** →
  `LoadImageAndAuth*` always fails → Android path switched to
  `LoadImageHeader/CheckImageHeader/LoadImage` + `BootLinux`
- Cosmetics: font too small (now picks coarsest ConOut mode), key
  repeat too fast (now drains + 250 ms debounce)

### Round-2 test points (`odm-uefi-linux-nosb.img`)

- Android entry → real Android 12 (was broken by VB-protocol absence)
- OpenDuo1 Linux entry → kernel 6.19 + rootfs `duo.root=linux` handoff
- Font size + key debounce checks

These are still NOT the device's own `boot_a` image — WOA's release
uses the same `2022.902.48` build but kernel/ramdisk bytes may differ
from what shipped. The definitive stock image still comes from
preflight extraction.

sha256 of the exact tested files is recorded in `EVIDENCE-LOG` at test
time (compare to `BUILD-ENVIRONMENT.md` table).

## Test 1 — UEFI display + app reach

```
fastboot boot artifacts/integrated/uefi_nosb.img
```

Expected: ABL loads image to RAM (no flash), BootShim copies payload
to `0x9FC00000`, UEFI DXE → BDS. Then:

- Vol-Down + Power at boot → **Bootloader Menu** → `OpenDuo1BootManager`
  (our menu, not the old fastboot menu — confirms `PcdBootloaderMenuFile`).
- Vol-Up + Power → UFP/FrontPage (stock behavior, unchanged).

**Pass**: menu text renders on device display. **Fail-stop**: black
screen >60 s → hold Power to reset; collect any serial output; do NOT
retry with flash. Note which display (left/right) renders.

## Test 2 — key input + navigation

- Vol-Up / Vol-Down move the `=>` cursor (SCAN_UP/DOWN via QcomButtonDxe).
- Power short-press selects (SCAN_SUSPEND).

**Fail-stop**: keys dead → menu still must auto-boot by timeout
(next test) — that path alone proves the build is non-bricking.

## Test 3 — timeout → Android default (the critical safety check)

Let the countdown expire with no key input: `android` entry runs
`LoadImageAndAuth`+`BootLinux` on `boot_<active slot>`.

**Pass**: device boots into the installed Android 12 — proves the
Android default return path works end-to-end. **Fail-stop**: boot
failure → device's next reboot is still stock (nothing was flashed);
investigate `BootLinux` logs before any Linux work.

## Test 4 — Bootloader + Recovery return

- Select **Qualcomm Bootloader** → `RebootDevice(FASTBOOT_MODE)` →
  ABL fastboot menu appears. Then `fastboot reboot` from host.
- Select **Android Recovery** → `RebootDevice(RECOVERY_MODE)` →
  stock recovery UI. Then reboot normally.

**Pass**: both reset-reason cookies land in the right ABL modes —
proves the preserved paths still work behind the new menu.

## Test 5 — one-shot marker (only if ESP exists per GPT inventory)

Create `\EFI\openduo1\oneshot` containing `recovery` on the ESP
(Phase 6 read-only gate — ESP *writes* still need approval; skip if
any doubt). Boot the image again → menu should select `recovery`
once, ignoring the file afterwards semantics TBD by device result.

## Results to record

`devices/<date>/ramboot-log.txt`: which image hash, display side,
keys working, each menu outcome, Android boot success, recovery/
fastboot landings, timings, any serial log captured.

## Stop conditions (all phases)

- `fastboot boot` rejected (`unlocked: no`) → unlock gate, user only.
- UEFI display/input dead → collect evidence, inspect protocols; do
  NOT flash anything.
- Android entry fails → fix Android return before any Linux entry.
- Anything asks for a persistent write (slot flag, flash, misc BCB)
  → STOP and ask.
