# Device Preflight (read-only) — Phase 6 gate

All steps are **read-only** or temporary. No partition, slot, variable
or persistent change is made. Stop conditions are listed per step.

Target device: Surface Duo 1 (Epsilon), AT&T,
`surface/duo-att/duo:12/2022.902.48/202209020048:user/release-keys`.

## 0. Preconditions

- `adb` + `fastboot` on host; USB-C data cable.
- User confirmed recent backups exist (unlock erases data).
- `devices/` output dir outside git for captured artifacts + hashes.

## 1. Identity & state capture (ADB, read-only)

```
adb devices
adb shell getprop ro.product.device              # expect: duo
adb shell getprop ro.build.fingerprint           # expect: the target fp
adb shell getprop ro.build.version.incremental   # expect: 202209020048
adb shell getprop ro.boot.slot_suffix            # a or b
adb shell getprop ro.boot.flash.locked           # 1=locked 0=unlocked
adb shell getprop ro.boot.verifiedbootstate      # green/orange
adb shell getprop ro.vendor.product.device
adb shell getprop ro.product.model               # Surface Duo
```

**Stop if**: fingerprint ≠ target, or device isn't Duo 1 — do not
proceed with any image built for Epsilon.

## 2. Bootloader state (fastboot, read-only)

Reboot to bootloader (user performs physical action):
`adb reboot bootloader` — this is a normal reboot, no write.

```
fastboot getvar product         # expect: Epsilon-class string
fastboot getvar unlocked        # yes/no
fastboot getvar secure          # yes/no
fastboot getvar slot-count
fastboot getvar current-slot
fastboot getvar version-bootloader
fastboot getvar all             # capture full output to log
```

**Stop if**: `unlocked: no` — `fastboot boot` of unsigned images will
be rejected. Then the decision point is the unlock gate (user action,
erases data). Never run `fastboot flashing unlock` ourselves; user
performs it after backup confirmation.

## 3. Partition inventory (read-only)

Via adb (root not required for reads of /dev/block by name? — verify;
fallback: `fastboot oem` info or dumps from recovery):

```
adb shell ls -l /dev/block/bootdevice/by-name/    # GPT labels (stable names!)
adb shell cat /proc/partitions
adb shell cat /proc/cmdline                     # current androidboot.* params
```

Record: presence of `boot_a`/`boot_b`, `recovery_a/b`, `dtbo_a/b`,
`misc`, `vbmeta_*`, `persist`, any `esp`/FAT partition, free space in
`userdata`. No `cat` of partition *contents* beyond headers we need —
and even those only via dd of the boot image (next step), never
calibration/modem/persist data.

## 4. Boot image acquisition (read-only dump)

```
adb shell "su -c 'dd if=/dev/block/bootdevice/by-name/boot_a of=/sdcard/boot_a.img'"
# unrooted fallback: pull via recovery/dumpstate or the OTA payload:
#   - download 2022.902.48 OTA zip (payload.bin) → extract boot.img
adb pull /sdcard/boot_a.img devices/2022.902.48/
shasum -a 256 devices/2022.902.48/boot_a.img
```

Also read `boot_b` if present and hash. **The stock image never enters
git** — only its parsed header fields go into
`docs/research/` notes and fixture descriptors.

## 5. Stock image header audit (host, read-only)

Parse with the repo tool (`src/common/bootimg.c` host build) or
`unpack_bootimg`:
- header_version (expect 2), page_size (expect 4096)
- kernel/ramdisk/second/dtb sizes + offsets
- cmdline, os_version, name, dtb_addr
- vbmeta/avb footer presence

Feeds: `tests/image-fixtures` descriptor update + image-packer
reference for `make-abl-image.sh`-style rebuilds.

## 6. Shim-gate GPIO check (read-only, if shell + devmem available)

Read TLMM register `0x03D79004` in both hinge positions to identify the
gate input (hall/fold vs key). If no devmem access, defer — menu key
bindings must NOT be based on this GPIO.

Resolved 2026-11-24: GPIO 121 = lid/hall sensor (device-verified); V2
uses the inverted gate (lid open → menu, lid closed → Android).

## 7. Output artifacts

- `devices/<date>/preflight-log.txt` (all command outputs, hashed)
- `devices/2022.902.48/boot_{a,b}.img` + sha256 (outside git)
- `state/EVIDENCE-LOG.md` rows for each verified fact
- `docs/research/GPT-LAYOUT.md` — partition table summary (names only)

## Gate checklist → Phase 6 RAM-boot test

- [ ] Fingerprint verified, device is Duo 1 AT&T `2022.902.48`
- [ ] Bootloader `unlocked: yes` (else unlock gate)
- [ ] `boot_a` image extracted, hashed, header = v2/4096
- [ ] GPT labels listed; ESP existence determined
- [ ] Active slot known; **no** `fastboot --set-active` used
      (linuxduobench needs it before `fastboot boot` — if ABL rejects
      our image without it, STOP and ask user; slot flags are writes)
- [ ] User ready to perform the physical fastboot boot steps
