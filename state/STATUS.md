# Project Status and Handoff

Updated: 2026-11-25 - V2 boot manager installed and verified; state synchronized during workspace reorganization



## 00. INSTALLED AND VERIFIED (2026-11-24 20:46)  - supersedes everything below where it disagrees

`boot_a` = `artifacts/release/odm-boot_a-install-v2.img` (sha256 ff662a6b...), written in fastbootd with user approval,
read back byte-for-byte. Rollback: `fastboot flash boot_a "$OPENDUO1_PRIVATE_EVIDENCE/recovery/staging/boot.img"` (in fastbootd).
Device-verified on the installed image (no PC image involved):
- Power on, Duo open: large-text menu -> OpenDuo1 Linux (Debian) after 5 s. ~52 s to login, both panels, duo-wc.
- Power on, Duo closed: stock Android (lid gate inverted by one instruction), no menu. Also the hardware fallback.
- Menu entries: Linux (default), Android (prompts "CLOSE the Duo now", reboots), Recovery (same prompt -> stock Recovery),
  Qualcomm Bootloader (fastboot). Linux -> Android: PS_HOLD reset or power-cycle with the Duo closed.
Open: menu text size is DrawUI-scaled (user to judge); Debian has no ECM driver on macOS (use serial or Wi-Fi);
an Android OTA would switch slots and drop the menu (user states Android is final).

## 0. Latest (supersedes sections 4-6 where they disagree)

- **Root cause of the random Linux hang:** upstream msm_dpu taking over the display pipeline that Mu's DisplayDxe
  leaves running for Windows. Evidence: ABL-direct 6/6; UEFI ~50 %; `msm.modeset=0` 10/10. **Fix:** power the display
  off via DisplayDxe's Display Power State protocol (GUID f352021d-...) before `BootLinux`, plus a simple-framebuffer
  + no-map reservation for the GOP FB. Results: workbench 10/10, **Debian 00115-v4 10/10** (KASLR on, msm + GPU up).
- Linux payload is read from `boot_<active>@0x3C00000` (`part:`), falling back to the fastboot RAM copy (`mem:`).
- Production hybrid (Mu `boot_nosb.img`: stock kernel/ramdisk/DTB byte-identical + lid gate + our UEFI) + Debian at
  60 MiB = `artifacts/release/odm-boot_a-install.img`. RAM-tested: lid open -> stock Android 14 s; lid closed -> menu
  -> Debian 32 s. Gate = TLMM GPIO 121 = lid/hall sensor.
- Next: user approval of `docs/operations/INSTALL.md`, then post-install verification (open/closed lid, all 4 entries,
  Linux->Android).

## 1. What this project is

An open-source **boot manager for the Surface Duo 1 (Epsilon, SM8150)** built on WOA Project Mu UEFI + BootShim.
Target end state (untethered, no PC): after a reboot the user picks **Android 12 (default)**, **OpenDuo1 Linux
(Debian 13, mainline 6.19)**, **Android Recovery** or the **Qualcomm Bootloader** from a menu with Vol Up/Down + Power.
Safety rules (CLAUDE.md / AGENTS.md): no persistent device write before Phase 12 and an explicit user approval of the
exact operation; prefer `fastboot boot`; Android stays default; host/QEMU results are not device results.

## 2. Architecture as built

- `src/common/` portable core (boot-image v0-2 parser, entries.cfg parser, load plan, menu state machine); 89 host
  checks pass (`scripts/run_host_tests.sh`, ASan/UBSan).
- `src/boot-manager/OpenDuo1BootManager.c` UEFI app, built **inside the Mu tree** as an FFS in FVMAIN; it replaces
  LinuxLoader as the `PcdBootloaderMenuFile` target (`scripts/mu_integrate.sh`, `patches/mu/0001`).
- `patches/mu/0002-bds-default-menu.patch`: `DeviceBootManagerPriorityBoot` enters the menu on every boot unless a
  FrontPage/UFP/alt-boot key request is present (the stock path needed Vol-Down held).
- Entries (compiled-in `DEFAULT_CFG`; no ESP exists on this device):
  - **Android** = `RebootDevice(NORMAL_MODE)`; the stock ABL then boots Android natively. Chain-loading the Android
    kernel from inside Mu (`BootLinux`) **hung on device** and is kept only behind `source = direct`.
  - **Linux** = `ObmBootStaged()` -> Mu `BootLinux` with an Android-format image (v2). The image is currently found by
    `part:boot@0x3C00000` in the production install; the `mem:` RAM scan remains a debug fallback.
  - **Recovery / Bootloader** = `RebootDevice(RECOVERY_MODE / FASTBOOT_MODE)`.
- The Android slot is picked **read-only** (`ObmPickBootPartition`, reads `PtnEntries`). Never use
  `FindBootableSlot/GetActiveSlot/MarkPtnActive`: they call `UpdatePartitionAttributes` = GPT write.
- `UpdatePartitionEntries()` must be called after `EnumeratePartitions()` or every partition lookup fails.
- Build: OrbStack amd64 VM `mu-build`, tree `/root/src/mu_andromeda_platforms` (see docs/research/BUILD-ENVIRONMENT.md).
  Test-only override for hands-free runs: `OBM_TEST_DEFAULT_ID=openduo1 OBM_TEST_TIMEOUT=5 scripts/mu_integrate.sh ...`
  (production default is Android after 8 s).

## 3. What works on the device (all via `fastboot boot`, zero persistent writes)

| Capability | Evidence |
|---|---|
| Menu renders, Vol Up/Down + Power work, 4 entries | user + device rounds 1-3 |
| Timeout selects Android, which boots stock Android | device |
| Linux boots from the menu: kernel 6.19 (GPU VA fix, `duo-root-6.19.0-00115-v4.img`, sha256 f40b3875...), Debian on `/dev/sda7`, usable console, no failed units | user on screen + serial |
| Linux -> Android return: `PS_HOLD` write (`devmem 0x0c264000 32 0`) -> stock Android in ~30 s, no key held | device, many times |
| Stock `boot_a` == official BMR boot.img (sha256 11a3e397...), boot_b backed up (outside git) | device read-only dumps |

## 4. Historical pre-fix investigation: Linux boot through UEFI was flaky

**Resolved by the display-power-off fix and superseded by §00; retained as evidence history.**

Identical image, identical inputs: sometimes boots, sometimes hangs. Failure signature: coloured mosaic on screen,
no USB gadget ever enumerates, screen later goes black; the watchdog resets to Android after ~10-15 min.
No kernel log is obtainable (pstore/ramoops header invalid after the reset; no serial).

| Series | Result |
|---|---|
| Peripheral-switch bisect (camera, sensors, venus, ...) | **Noise.** Withdrawn: V1 (everything off) later failed on repeat; `/init` reads all `duo.*` switches only after the panel step, so they cannot explain a hang before the first text. |
| Same image repeated: V1 P/F/P; V11 (no panel module) P/P/F | flakiness is intrinsic to the UEFI handoff, ~50 % |
| `+ nokaslr`: V12 workbench 6/6; V13 Debian 3 pass, 1 fail (run 3 failed) | 9/10 combined (p~1 % under a 50 % null) -> probably helps, **does not fix** |

Hypotheses not yet tested: UEFI leaves hardware active at handoff (display scan-out from `0x80600000`, which Linux sees
as ordinary System RAM; USB; UFS); Mu `BootLinux` DT/memory-node differences versus ABL; `PreparePlatformHardware`;
timing (the 8 s pre-handoff pause, the full-RAM scan). **Missing control: the same Linux image booted by plain ABL
`fastboot boot` N times** (parent project reports it reliable) - run this first.

## 5. Historical pre-install gap list (closed by §00)

1. **Payload storage.** The RAM scan only works because `fastboot boot` leaves the image in a free-RAM download buffer
   (type 7). A flashed device has no such buffer. Design: read the embedded Linux image from `boot_a` by offset via
   BlockIo (read-only), validate with `obm_bootimg_parse`, hand to `BootLinux`.
2. **Production hybrid image never run on a device.** `odm-dualboot-2022.902.48-nosb.img` (WOA 2022.902.48 DualBoot
   image + our payload) has not been booted. Its patched kernel gates UEFI on a GPIO read (Program.cs shellcode reads
   `0x03D79004` bit0; BOOT-CHAIN.md transcription error corrected); which physical input that is (key vs
   hinge/hall) is unknown. Needed: Android by default, menu only on the chosen condition.
3. **Persistent install (Phase 12) is the dangerous step.** Read `references/linuxduobench-sam1am/CLAUDE.md` and
   `docs/brick-record.md` first: the original author permanently bricked a Duo 1 after writing `boot_a`+vbmeta, with no
   public EDL loader. Any flash needs: exact target/impact/rollback written down, evidence that the hybrid image boots
   reliably under `fastboot boot`, and the user's explicit approval of that command. Not started; nothing authorised.
4. One-shot selection / Linux-to-Android policy without an ESP (UEFI variables are emulated and non-persistent).
5. Menu legibility: `SetMode()` garbles the display (device-confirmed); needs DrawUI or a different font route.

## 6. Historical pre-install next-step list (completed or superseded)

1. ABL-direct control: boot `linux-k115-v13` equivalent through ABL `fastboot boot` 10x; compare with UEFI path.
2. Make the failure observable: paint progress colours into the scan-out memory from `/init`
   (`dd`/`/dev/mem`, STRICT_DEVMEM is off) to see whether a failing run reaches `/init`; or have UEFI log to a RAM
   region that survives and is read by Linux. Also diff `/proc/iomem` + `/proc/device-tree/memory*` from good UEFI
   boots vs ABL boots.
3. Try handoff variants: no RAM scan (fixed copy), shorter/no pause, display off before `ExitBootServices`,
   `nokaslr` + `maxcpus=1`, mirror ABL's `PreparePlatformHardware`/SCM calls.
4. Implement the `boot_a`-offset payload loader + host tests; keep `mem:` as a debug source.
5. Boot the production hybrid image with `fastboot boot`; identify the gate input; define Android-default behaviour.
6. Only then write the Phase 12 install + rollback plan and ask the user for approval.
7. Refresh docs (RAM-BOOT-TEST, LOADER-CONTRACTS, BUILD-ENVIRONMENT hashes), license audit, release notes.

## 7. Operating notes (hard-won)

- Flow: `adb reboot bootloader` -> check `fastboot devices` -> `fastboot boot <img>`. Verify the push really happened
  (output is sometimes truncated). Android default timeout is why a slow human sees Android.
- `scripts/repeat_boot_test.sh` (SSH, workbench payload) and `scripts/repeat_boot_serial.py` (serial, Debian payload;
  needs `DUO_ROOT_PW` in the environment) run N-boot tests and reset via PS_HOLD.
- Workbench payload: root over USB-NCM `10.66.0.1` (bind to the host interface, e.g. `ssh -b <en9 ip>`; the host proxy
  interface `utun4` swallows 10.66.0.1 when the NIC is absent - false "port open"). Debian payload: gadget is ACM+ECM,
  macOS shows no NIC; use the serial `/dev/cu.usbmodemduo_linux1`; Wi-Fi SSH is dropped by nftables (only `usb0`).
  SSH key: `$OPENDUO1_SSH_KEY` (default `$HOME/.ssh/openduo1_ed25519`; user `duo` on Debian). The root console password was supplied by the user
  in chat and is deliberately not stored anywhere in the repo.
- Never read a probe failure as a device failure unless USB/NIC also vanished (one false alarm came from the key file
  disappearing during an external workspace clean-up).
- Host: macOS arm64, system Python 3.9 (no backslashes in f-string expressions), no `timeout` command, tool calls
  capped at ~4m40s - run long loops in the background and poll.
- `artifacts/`, `devices/`, `references/upstream/` are git-ignored; rebuild with the scripts. Test payloads:
  `artifacts/esp/EFI/openduo1/linux-k115-*.img`, built by `scripts/build_memimg.py`, `repack_bootimg.py`, `patch_init.py`.

## 8. Device-write status

**Superseded by §00:** `boot_a` was written on 2026-11-24 in fastbootd with explicit user approval
(`odm-boot_a-install.img`, then `odm-boot_a-install-v2.img`; both read back byte-for-byte, AVB footer
intact, boot_b untouched). ABL fastboot refuses boot_a writes ("Device Error") — fastbootd is the
documented route. Rollback: `fastboot flash boot_a "$OPENDUO1_PRIVATE_EVIDENCE/recovery/staging/boot.img"` in
fastbootd. No other partition, GPT or slot state was modified. Bootloader is unlocked (orange),
user-controlled.
