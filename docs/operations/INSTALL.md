# Install and rollback (Phase 12) — requires explicit user approval of the exact command

## What gets written (and nothing else)

| Item | Value |
|---|---|
| Target | `boot_a` only (the **active** slot; verify `current-slot: a` first) |
| File | `artifacts/release/odm-boot_a-install.img`, 96,243,712 B, sha256 `270676bddb95c8d8b5fa4758dfefc5503e593d8f6203562b7dc1f998fb55d216` |
| Layout | hybrid boot image @0 (stock 2022.902.48 kernel/ramdisk/DTB byte-identical + WOA lid gate + OpenDuo1 UEFI), Debian boot image `duo-root-6.19.0-00115-v4` @0x3C00000; last 4.4 MiB of the 96 MiB partition untouched (stock AVB footer stays) |
| Not touched | vbmeta_*, dtbo_*, abl_*, boot_b, GPT, slot flags, avb_custom_key, lock state, userdata |

Command (only after approval), run in **fastbootd** (`adb reboot fastboot`; ABL fastboot returns "Device Error" for boot_a): `fastboot flash boot_a artifacts/release/odm-boot_a-install.img`

## Pre-flight checks (read-only, all must pass)

1. `fastboot getvar unlocked` = yes, `fastboot getvar current-slot` = a.
2. Rollback file present and verified: `$OPENDUO1_PRIVATE_EVIDENCE/recovery/staging/boot.img` (default `$HOME/private/openduo1-evidence/recovery/staging/boot.img`), 100,663,296 B,
   sha256 `11a3e397...` (official BMR boot = current device boot_a, first 51,187,712 B = `452c47b8...` both sides).
3. The install file was RAM-tested with `fastboot boot` (2026-11-24): lid open -> stock Android; lid closed -> menu ->
   Debian; Debian 10/10 with the display-off fix.

## Rollback

From fastboot (reachable with `adb reboot bootloader`, the menu's "Qualcomm Bootloader" entry, or the ABL boot-select
menu: hold Power, press Volume Up, release, choose "Enter fastboot" - ABL runs before boot_a is read):
`fastboot flash boot_a "$OPENDUO1_PRIVATE_EVIDENCE/recovery/staging/boot.img"` (restores the partition byte-for-byte).

## Why this is not the brick path

The documented Duo 1 brick (references/linuxduobench-sam1am/docs/brick-record.md) combined a self-signed vbmeta,
`avb_custom_key`, sgdisk slot-flag edits and **locking**. This install writes only boot_a on an unlocked device - the
same operation as the WOA Dual Boot guide - and keeps ABL, vbmeta, GPT and slot state untouched. The Android path
after install is the stock kernel (gate falls through when the lid is open), independent of the UEFI code.

## Usage after install

- Android (default): power on with the Duo open.
- Menu: power on and close the Duo immediately, open after ~5 s -> Volume Up/Down + Power. Default Android after 8 s
  (it reboots; keep the Duo open for Android).
- Linux -> Android: reset (PS_HOLD write) or power-cycle with the Duo open. `reboot` hangs on this phone (known).

## Caveats

- An Android OTA writes the inactive slot and switches to it: the menu disappears (Android keeps working). Do not flash
  this image onto the inactive slot after an OTA; rebuild against the new boot image first. Disable automatic updates.
- The menu text is small (SetMode garbles the panel; open item).

## V2 (supersedes the usage section above once installed)

File `artifacts/release/odm-boot_a-install-v2.img`, 96,243,712 B, sha256
`ff662a6ba04a2b78ee474389c3f2136bc6d66e2e333598ff61c47a1b11f344ad`. Same layout and write procedure (fastbootd,
`fastboot flash boot_a <file>`), rollback unchanged. Behaviour:
- Normal power-on (Duo open): menu with large text; Linux starts after 5 s unless another entry is chosen.
- Power-on with the Duo closed: stock Android directly (also the hardware fallback if the menu ever breaks).
- Menu "Android 12" / "Android Recovery": shows "CLOSE the Duo now", restarts after 5 s; closed -> Android/Recovery.
