# Evidence Log

  -----------------------------------------------------------------------------------------------------------------------------------------------------------
  Date         Claim / test      Evidence type   Source / commit / hash                                                             Result      Notes
  ------------ ----------------- --------------- ---------------------------------------------------------------------------------- ----------- -------------
  2026-11-20   Device build is   User-provided   `surface/duo-att/duo:12/2022.902.48/202209020048:user/release-keys`                Confirmed   No
               AT&T              ADB output                                                                                                     serial/IMEI
               `2022.902.48`                                                                                                                    recorded

  2026-11-20   WOA Project Mu    Upstream docs   https://github.com/WOA-Project/mu_andromeda_platforms                              Confirmed   Does not
               lists Epsilon                                                                                                        upstream    prove Linux
               UEFI and Windows                                                                                                                 boot
               bootability                                                                                                                      

  2026-11-20   WOA dualboot      Upstream docs   https://github.com/WOA-Project/SurfaceDuo-Guides/blob/main/Install/DualBoot.md     Confirmed   Persistent
               guide uses                                                                                                           upstream    flash not
               `SM8150_EFI.fd`                                                                                                                  authorized
               and tests with                                                                                                                   
               `fastboot boot`                                                                                                                  
               before flash                                                                                                                     

  2026-11-20   SimpleInit docs   Upstream docs   https://github.com/edk2-porting/renegade-project.org/blob/master/en/multiboot.md   Confirmed   Android 12
               show Android,                                                                                                        upstream    example is
               Recovery and                                                                                                                     Xiaomi Mix
               Linux Mainline                                                                                                                   2S, not Duo 1
               entries                                                                                                                          

  2026-11-23   All 10 upstream    Clone + sha256  `git rev-parse HEAD` per clone; `state/` matrix                                    Confirmed   Depth-1
               repos pinned                       in `docs/research/SOURCE-MATRIX.md`                                                           clones under
                                                                                                                           references/upstream

  2026-11-23   Hybrid payload =   Source          `mu_ap/build_appendable_payload_epsilon.sh`, `BootConfig/BootConfigShim.S`,        Confirmed   FD 0x9FC01000
               BootConfigShim+                    `BootConfig/build_appendable_payload.sh`                                                    size 0x2EF000
               FD+cfg, 3 MiB to
               0x9FC00000

  2026-11-23   Kernel-shim GPIO   Source          `patcher/dualbootimagepatcher/src/main.c` Epsilon shellcode: `0x03D70904` bit0     Confirmed   GPIO identity
               gate decides                       (0 → UEFI copy, 1 → Android). Zeta uses `0x0F100004` = TLMM GPIO0 IN_OUT                     = hall/fold per
               Android vs UEFI                                                                                                                guide, NOT vol
                                                                                                                                             key — unverified

  2026-11-23   Vol↓+Power →       Source          `mu_oem_sample` + `AndromedaPkg/Library/MsBootPolicyLib`: BootloaderMenu checked   Confirmed   Needs device
               Bootloader Menu                    first; Vol↑+Power → UFP                                                                     validation
               (LinuxLoader FFS)

  2026-11-23   LinuxLoader forces  Source          `QcomModulePkg/Application/LinuxLoader/LinuxLoader.c`: `BootIntoFastboot=TRUE`    Confirmed   Dead
               fastboot menu                      hardcoded; key check commented out                                                          LoadImageAndAuth
                                                                                                                                             path present

  2026-11-23   In-UEFI Android    Source          `QcomModulePkg/Library/BootLib/{LinuxLoaderLib,BootLinux}.c`: img-hdr v0-v3        Confirmed   x0=dtb handoff;
               loader exists                      parse, slot select, AVB(AVB_LE, unlocked tolerant), DTB+DTBO merge,                          not EFI stub
                                                  UpdateCmdLine, ExitBootServices → kernel(x0=dtb)

  2026-11-23   Menu keys          Source          `BootLib/MenuKeysDetection.c` + `FastbootMenu.c`: SCAN_UP/DOWN nav,              Confirmed   50 ms timer
               Vol±/Power                         SCAN_SUSPEND=Power select, WaitForEvent loop                                               poll

  2026-11-23   Reboot reasons     Source          `BootLib/ShutdownServices.c::RebootDevice` → ResetSystem(cold)+STR_RESET_PARAM   Confirmed   NORMAL/
               return to ABL                      cookie read by ABL                                                                          RECOVERY/FASTBOOT

  2026-11-23   UEFI variables     DSC PCD         `SurfaceDuo1.dsc`: `PcdEmuVariableNvModeEnable|TRUE`                              Confirmed   BootNext
               non-persistent                                                                                                                unusable; need
                                                                                                                                             ESP marker

  2026-11-23   FAT (ESP) support  FDF             `FatPkg/EnhancedFatDxe/Fat.inf` in FVMAIN                                         Confirmed   ESP existence
               compiled in                                                                                                                   on-device GPT
                                                                                                                                             unverified

  2026-11-23   No FDT config      grep            No `gFdtTableGuid` install site in SurfaceDuo1Pkg/Silicon                          Confirmed   Linux stub
               table installed                                                                                                               needs wrapper;
                                                                                                                                             booti path free

  2026-11-23   Project Mu needs   Upstream docs   `mu_ap/README.md` + build scripts: stuart/CLANGPDB, aarch64-linux-gnu, py3.10,     Confirmed   amd64 container
               x86_64 host                        dotnet; `PlatformBuild.py`                                                                  test queued

  2026-11-23   OrbStack amd64     Host test       `orb run`/`docker --platform linux/amd64 ubuntu:24.04`: `uname -m`=x86_64; shell   Partial     apt/dpkg too
               works, slow                        loop OK; full apt toolchain install >15 min (killed)                                          slow under emu;
                                                                                                                                             dedicated x86_64
                                                                                                                                             may be needed

  2026-11-23   Stock Epsilon      Repo contents   `mu_ap/ImageResources/Epsilon/`: kernel=patchedkernel 35,117,072 B; dtb            Confirmed   Our 2022.902.48
               parts in repo                      4,229,414 B; ramdisk 11,829,324 B — WOA reference build inputs                              image must supply
                                                                                                                                             its own parts

  2026-11-23   OrbStack amd64     Host test       `orbctl create ubuntu:noble --arch amd64 mu-build`: uname=x86_64; apt slow due   Confirmed   VM approach is
               VM usable                            to IPv6 timeouts (IP 2001:2::f6); `Acquire::ForceIPv4` → build-essential 67s                the build path

  2026-11-23   Toolchain pinned   Versions        clang/LLVM 18.1.3, aarch64-gcc 13.3.0, python 3.12.3, dotnet-sdk 8.0.134,      Confirmed   See
               in mu-build VM                     uv + pip-requirements.txt set; nuget/mono shims from upstream build_setup.sh                BUILD-ENVIRONMENT.md

  2026-11-23   stuart_setup+      Build log       `/root/mu_build.log` in mu-build: all submodules resolved, "Updated/Verified    Confirmed   stuart_build
               stuart_update                         5 dependencies" Success                                                                   running (Phase 4)

  2026-11-23   BootLinux load     Source          `BootLinux.c::UpdateBootParams` + `QcomModulePkg.dec` PCDs +                    Confirmed   Replicated in
               placement                          `UefiPlatEpsilon.cfg` Kernel region 0xA0000000/0x05700000: kernel+0x80000,                  src/common/
               policy                               ramdisk packed at top, dtb below (2 MiB+page reserve)                                       loadplan.c

  2026-11-23   Host core logic    Unit tests      `scripts/run_host_tests.sh`: 89 checks, ASan+UBSan clean — v2 parse, bad      Confirmed   Host-only;
               works                                magic/truncated/page2048, entries cfg, loadplan addresses, menu nav/                       no device
                                                  timeout/fallback-chain/one-shot/stale-marker/disabled-entry                                  claims

  2026-11-23   ABL Linux-image    Upstream        linuxduobench `tools/linux/abl/{make-abl-image.sh,abl-bootimg.py}`: header     Confirmed   Kernel<60MiB,
               contract           source          v2 fields+addrs copied from accepted reference; DTB needs /memory,                          ramdisk<40MiB;
                                                  qcom,msm-id/board-id, overlay-sink+__symbols__; kernel Image.gz;                             --set-active is
                                                  layout header|kernel|ramdisk|dtb                                                            a write — gated

  2026-11-23   Baseline Epsilon   Build + sha256  stuart_build RELEASE, 308 modules, `/root/mu_build.log` = Success. `SM8150_EFI.fd`   Confirmed   All hashes in
               build succeeds                     = 3,076,096 B (0x2EF000); FD/shims/payloads/4 boot images hashed                            BUILD-ENVIRONMENT.md

  2026-11-23   OBM app compiles   Build + sha256  `mu_integrate.sh` → FDF `INF` + DSC `[Components]` + PCD repoint; build Success;   Confirmed   `.efi`=150,528 B;
               + lands in FVMAIN                   `6f4b1d2a-…OpenDuo1BootManager.ffs` in FVMAIN; `BootMenu/AutoGen.c`                        4 fixes needed (libc
                                                  `_gPcd_FixedAtBuild_PcdBootloaderMenuFile` = our GUID; new FD+imgs hashed                  macros, arg order,
                                                                                                                                         app hook, DSC block)

  2026-11-23   Parser validates   Host tool       `tests/host/imginfo` on built `uefi.img`/`boot.img`: v2, page 4096, kernel/        Confirmed   WOA reference
               real v2 images                     ramdisk/dtb offsets+sizes consistent, loadplan in-region (dtb 0xA49B5000 <             parts, NOT the
                                                  ramdisk 0xA4BB6000 < region top 0xA5700000)                                              2022.902.48 image

  2026-11-23   Real 2022.902.48   WOA release +   `Surface.Duo.1st.Gen.UEFI-v2611.01.Dual.Boot.zip` boot.img sha256 `483d2c31…`      Confirmed   Public release
               header fields       imginfo        v2 p4096: kernel_addr 0x8000, ramdisk_addr 0x1000000, second 0, tags 0x100,             artifact; device's
                                                  os_version 0x16000178, dtb_addr 0x1f00000; ramdisk 11,829,324 B, dtb 4,229,414 B       own img pending
  --------------------------------------------------------------------------------------------------------------------------------------------------------
| 2026-11-23   | Build is          | Rebuild + sha256 | Full pipeline re-run in mu-build: `SM8150_EFI.fd` `021e2ec5…`,     | Confirmed   | Bit-for-bit   |
|              | bit-reproducible  |                  | `uefi.img` `f63184c4…`, `boot.img` `a25423ab…` + nosb variants    |             | identical on  |
|              |                   |                  | identical to recorded hashes                                       |             | toolchain pin |
| 2026-11-23   | WOA DualBoot img  | Binary layout    | `kernel_size` 0x247d810; FD `_FVH` at ksec+0x217e810, len         | Confirmed   | Payload =     |
|              | payload layout    | inspection       | 0x2ef000, sha256 `9f979590…` (their v2611.01 FD); payload = last  |             | last 3 MiB of |
|              |                   |                  | 3 MiB of kernel section = BootConfigShim+FD+cfg(64KiB area)       |             | kernel sect.  |
| 2026-11-23   | Spliced test img  | Host construct   | `odm-dualboot-2022.902.48-nosb.img` `5730be80…` + sb `867c4c9c…`  | Confirmed   | Real 2022.    |
|              | built             | + imginfo        | = WOA 2022.902.48 base + our payload; parse+loadplan OK           |             | 902.48 base,  |
|              |                   |                  |                                                                    |             | not device's  |
| 2026-11-24   | Device already    | Parent evidence  | `evidence/public/device-inventory-redacted.md`: Duo 1 duo-att     | Confirmed   | From sibling  |
|              | unlocked, GPT     | (Nov-19)         | 2022.902.48 match; Nov-19 ramboot log: `orange/unlocked`; GPT     |             | OpenDuo1 work |
|              | mapped, NO ESP    |                  | mapped — no `esp`/`win` partition exists                          |             | — same device |
| 2026-11-24   | Device's own      | BMR extract +    | `$OPENDUO1_PRIVATE_EVIDENCE/recovery/staging/boot.img` sha256 `11a3e397…`   | Confirmed   | Official MS   |
|              | stock boot.img    | imginfo          | (official BMR `ota_b1-12-customer_att_2022.902.48.zip`): v2/4096, |             | recovery pkg, |
|              | parsed            |                  | k_addr 0x8000 rd 0x1000000 dtb_addr 0x1f00000 os 0x16000178;      |             | fingerprint   |
|              |                   |                  | loadplan OK — fields == WOA-derived reference                      |             | exact match   |
| 2026-11-24   | Linux 6.19        | Parent evidence  | `ramboot-6.19-evidence.md`: kernel boots via `fastboot boot`,     | Confirmed   | ABL path      |
|              | RAM-boot proven   | (Nov-19)         | both DSI panels lit, RNDIS+dropbear up; reboot hang → cold boot   |             | proven; UEFI  |
|              | on this device    |                  | restored stock Android — `fastboot boot` safety loop demonstrated |             | path pending  |
| 2026-11-24   | FIRST DEVICE TEST | fastboot boot +  | `fastboot boot uefi_nosb.img` (RAM, zero writes): BootShim→UEFI   | Confirmed   | DEVICE PASS:  |
|              | of integrated UEFI| on-device view   | ran — no-key boot landed on aka.ms/devicerecovery QR (expected  |             | menu renders; |
|              |                   |                  | default); **Vol-Down hold → OpenDuo1BootManager menu drawn +    |             | linux entry   |
|              |                   |                  | navigable**. Selecting Linux → esp: source absent → fallback    |             | failed as     |
|              |                   |                  | chain → RebootDevice(RECOVERY_MODE) → stock "no command" scrn   |             | designed      |
---

## Device rounds 2-7 (2026-11-24, all `fastboot boot`, zero persistent writes)

| Finding | Evidence | Status |
|---|---|---|
| `FindBootableSlot`/`GetActiveSlot` write GPT (`MarkPtnActive` -> `UpdatePartitionAttributes`) | Source: `PartitionTableUpdate.c:463-476,1663`. The Android entry used it; it returned NOT_FOUND only because PtnEntries was empty. Replaced by read-only `ObmPickBootPartition` (reads `PtnEntries`, no writes). | Source fact; fixed |
| `PtnEntries`/`PartitionCount` filled only by `UpdatePartitionEntries()`, never called | Device: "Android 12 failed: not found"; LTO also pruned the dependent strings from the .efi. After the fix: `boot_a attr=0x7F00.. active=1 prio=3`, `boot_b active=0 prio=3`, image 51,187,712 B | Device-confirmed |
| `obm_strtoul` ignored the base (decimal parse) -> `mem:a0480000` = NULL -> Synchronous Exception | Device: crash after "Booting OpenDuo1 Linux"; fixed with `AsciiStrHexToUintn` | Device-confirmed |
| `SetMode()` text-mode change garbles the display | Device: mosaic screen with it, clean menu without | Device-confirmed |
| Chain-loading Android kernel from Mu UEFI (`BootLinux`) hangs | Device: stops after "image read, calling BootLinux" | Device-confirmed; entry now reboots instead |
| Android entry = `RebootDevice(NORMAL_MODE)` boots stock Android | Device: menu timeout -> Android booted | Device-confirmed |
| WOA gate: patched kernel head reads a GPIO word (0x03D79004 bit0) and only enters UEFI when it is 0 | `SurfaceDuoDualBootKernelImagePatcher/Program.cs` shellcode | Source fact |
| Embedded Linux image is NOT at ksec+0x400000 = 0xA0480000 | Device: bytes there `FF 14 AE FC FB DE 41 B4`; memmap type=4 [A0000000,A5700000); 0 `ANDROID!` hits in 0xA0080000..+0x2400000 | Device-confirmed; location unknown |
| RAM scan located a Linux image and handed off; Linux 6.19 enumerated on USB | Host `ioreg`: "Surface Duo mainline" VID 0x18d1 PID 0x4de7; `en9` 10.66.0.2/24; 10.66.0.1:22 accepts TCP. Screen = coloured noise (framebuffer format mismatch, inference). SSH not yet logged in: probed before sshd was ready | Device-observed; login pending |

## Device rounds 8-12 (2026-11-24, `fastboot boot`, zero persistent writes)

| Finding | Evidence | Status |
|---|---|---|
| **Linux boots from the Mu UEFI menu and accepts SSH** | Menu -> "OpenDuo1 Linux" -> `BootLinux` handoff: `Linux duo 6.19.0-00092 aarch64`, root login with `openduo1_ed25519` over USB gadget (host-bound `-b 10.66.0.2`). `/dev/dri/card0`, `fb0 msmdrmfb 1350x1800`, both DSI panels `connected enabled`, `dsi errors 0`. Mu appended `androidboot.serialno`, `msm_drm.dsi_display0/1`, `androidboot.dtb_idx=1` to the cmdline. | Device-confirmed (RAM workbench payload) |
| Colour mosaic on screen is transient | Appears between `ExitBootServices` and `msm_dpu` taking over (fbcon on UEFI-left framebuffer); gone once `msmdrmfb` registers (~2 s) | Inference, consistent with dmesg |
| **Linux -> Android return works** | `sync; devmem 0x0c264000 32 0` (PS_HOLD) over SSH; device back in stock Android with adb after ~35 s, no key held, no RAM image | Device-confirmed |
| Embedded image is only reachable in the `fastboot boot` download buffer | RAM scan: stock boot_a copies @87500000/9AB17000 (type 4), our hybrid @CE999000 and embedded Linux @CED90000 (type 7). Not at ksec+0x400000. Type 7 = free RAM -> NOT usable for a persistent install | Device-confirmed; storage design must change (read Linux from `boot_a` by offset) |
| `duo-root-6.19.0-00108.img` / `00114-v2` are wrong payloads | 00108: no `duo.root`, empty authorized_keys. Latest (GPU VA fix) is `duo-root-6.19.0-00115-v4.img` sha256 f40b3875… (STATUS.md) | Fixed: 00115-v4 embedded |
| `00115-v4` (Debian, `duo.root=linux`) via UEFI path: USB gadget vanished, screen black within minutes | No SSH login; device gone from USB; no logs captured | Device-observed; root cause unknown |
| `10.66.0.1` is intercepted by the host proxy (`utun4`, 198.18.0.1) when `en9` is absent | `route -n get 10.66.0.1`; false "port 22 open" | Fact; probes bound to USB iface |

## Bisect of the `00115` failure (2026-11-24, `fastboot boot`, zero persistent writes)

All variants: 00115 kernel/DTB + its initramfs + our authorized_keys, test UEFI that defaults to Linux after 5 s
(`OBM_TEST_DEFAULT_ID`, hands-free). Flags are the workbench `duo.*` switches.

| Variant | Peripheral switches | Result |
|---|---|---|
| k115ws | none (everything enabled) | black screen, no USB, auto-reboot to Android — **fails** |
| V1 | all disabled incl. `duo.nolpm=1` | boots, SSH, `/dev/dri`, Android return via PS_HOLD ~32 s — **pass** |
| V2 | all disabled except LPM enabled | boots, SSH, alive >4 min — **pass** (LPM is NOT the culprit) |

Methodology note: an apparent "LOST at check 14 / Permission denied (publickey)" at 23:31:47 was a **false alarm** —
the workspace (and the SSH key file) was removed at 23:32 by an external clean-up; the device was still up
(re-checked: `up 4 min`). Probes must not be read as device failure unless `en9`/USB also disappears.

## Correction + KASLR finding (2026-11-24)

The per-peripheral bisect (camera/sensors/venus/…) was **noise**: the same image is flaky on its own.
Controls: V1 (all peripherals off) P/F/P; V11 (same, no panel module) P/P/F. Boot success through the UEFI path is
~50 % with identical inputs. The `/init` reads every `duo.*` switch only after the panel step, so a hang that leaves the
mosaic on screen cannot be caused by those switches. pstore is not usable (ramoops header invalid after the reset).

| Variant | Change vs V1 | Runs | Result |
|---|---|---|---|
| V12 | cmdline `+ nokaslr` | 6 | **6/6 pass** (alive, SSH, PS_HOLD return each time) |

Probability of 6/6 at a true 50 % rate = 1.6 %. CONFIG_RANDOMIZE_BASE=y in the kernel; Mu `BootLinux` supplies the
RNG-backed seed. Statistical evidence, not a root-cause proof: more runs and the Debian root image pending.
Tooling: `scripts/repeat_boot_test.sh` (N-run harness), `scripts/patch_init.py`, `scripts/repack_bootimg.py`.

## Milestone: Debian (00115-v4, GPU VA fix) booted from the Mu UEFI menu (2026-11-24)

Test image: `odm-uefi-k115-v13-nosb.img` = integrated test UEFI (menu defaults to Linux after 5 s) + Linux image embedded
(`duo-root-6.19.0-00115-v4.img`, cmdline `... duo.root=linux nokaslr`). RAM boot via `fastboot boot`, zero persistent writes.

| Observation | Source |
|---|---|
| Screen: Linux console reached and interactive (user-reported) | user |
| Serial `/dev/cu.usbmodemduo_linux1` shows `duo1 login:`; root console login OK | host serial |
| Kernel `6.19.0-00114` (build #14 incl. series-local/0115 GPU fix), root `/dev/sda7` ext4 rw, `systemctl --failed` empty | `uname`, `findmnt`, systemd |
| Network up on device: `usb0` 169.254.66.1, `wlan0` <redacted-lan-ip>; sshd active, key in `/home/duo/.ssh/authorized_keys` = `openduo1_ed25519` | serial |
| Host cannot see a USB NIC: this Debian gadget is ACM + **ECM**, macOS has no ECM driver. Wi-Fi SSH is dropped by nftables (only `usb0` allows 22). Both are host/OS config, not boot-manager issues. | `configfs functions`, `nft list ruleset` |
| Boot reliability: with `nokaslr` 6/6 (workbench payload) + this Debian boot; without it ~50 % | harness logs |

Open: confirm Debian reliability over >=5 repeated boots; production path (no PC) still needs the payload read from
`boot_a` instead of the fastboot download buffer.

## V13 repeat (serial harness, 2026-11-24)

`scripts/repeat_boot_serial.py odm-uefi-k115-v13-nosb.img 6 30`: run 1 PASS (65 s), run 2 PASS (63 s), run 3 **FAIL**
(no login prompt in 300 s; screen: mosaic, then black; USB absent). `nokaslr` therefore does not eliminate the flake.
Combined `nokaslr` record: 9 pass / 1 fail. Status and next steps: `state/STATUS.md`.

## ROOT CAUSE of the flaky Linux handoff: msm_dpu taking over the display Mu leaves running (2026-11-24)

All `fastboot boot`, zero persistent writes; payload V1 = 00115 kernel + workbench initramfs, KASLR **on**.

| Variant | Change | Runs | Result |
|---|---|---|---|
| ABL-direct V1 | no UEFI at all | 6 | 6/6 |
| UEFI V1 | baseline | many | ~50 % |
| UEFI V1Q | stop USB controllers before handoff | 1 | 0/1 (dropped) |
| UEFI V1F | inject simple-framebuffer + no-map reservation for the GOP FB | 10 | 9/10; the failure left a **black** screen (display torn down) |
| UEFI V1M | V1F + `msm.modeset=0` (msm DRM never starts) | 10 | **10/10** |
| UEFI V1D | V1F + display powered off via DisplayDxe's Display Power State protocol (GUID f352021d-9593-4432-bf04-67b9f3b76008, present in the DisplayDxe binary), msm enabled | 10 | **10/10** |

ABL vs UEFI good-boot snapshot: identical `/proc/iomem` and `/memory` -> not a memory-map issue.
Conclusion: DisplayDxe (Windows-oriented binary) leaves MDSS/DSI scanning out for the OS; upstream msm_dpu taking over
that pipeline intermittently hangs the SoC. Powering the display off in UEFI first lets msm cold-start (as after ABL).
Debian (00115-v4, `duo.root=linux`, no nokaslr) with the fix: login in 34 s, msm owns both DSI panels (`enabled On`),
GPU firmware (a630_sqe/a640_gmu/zap) loaded, duo-wc active, no failed units. 10-run Debian repeat in progress.
`nokaslr` is no longer needed.
| Debian 00115-v4 (`duo.root=linux`, KASLR on) via UEFI with display-off fix | `repeat_boot_serial.py odm-uefi-debian-dispoff-nosb.img 10 30` | **10/10** (login in 64-66 s, alive after 30 s, PS_HOLD return each time) |

## Production hybrid layout on device (2026-11-24, `fastboot boot`, zero persistent writes)

- Mu `boot_nosb.img` = stock 2022.902.48 kernel/ramdisk/DTB (byte-identical to device `boot_a`: kernel fe283049...,
  ramdisk f3cff514..., dtb b5e81e63...) + the WOA gate shellcode + our UEFI payload.
- `make_install_image.py` layout (hybrid @0, Debian 00115-v4 @0x3C00000, 96 MiB partition, 4.2 MiB free tail):
  `fastboot boot` with the device open -> **stock Android 4.14.190 up in ~14 s**, UEFI not entered.
- Gate identity: TLMM GPIO 121 (0x03D79004 = 0x03000000 + SOUTH 0xD00000 + 121*0x1000 + 4). Not a volume key (those
  are PMIC GPIOs). WOA DualBoot guide l.220-221: open at power-on = Android, closed = UEFI -> hall/lid sensor.
  (docs/research/BOOT-CHAIN.md's "0x03D70904" is a transcription error.)
- Lid closed at kernel entry (device closed *before* `fastboot boot`, opened ~5 s later): gate -> Mu UEFI ->
  OpenDuo1 menu -> "OpenDuo1 Linux" -> Debian 00115-v4: login prompt +38 s after push, `/dev/sda7`, both DSI panels
  `enabled On` (msm), duo-wc active, no failed units. First run with the lid open (opened too late) -> Android in 9 s.
  => Full untethered user flow verified with the exact install-layout file, except that the Linux payload was found
  via the `mem:` scan (test build) instead of `part:boot@3c00000` (production build), which needs the flashed layout.

## Install attempt 1 (2026-11-24 19:25, user-approved `fastboot flash boot_a odm-boot_a-install.img`)

- Pre-flight: unlocked yes, current-slot a, partition-size boot_a 0x6000000, install sha256 270676bd..., rollback 11a3e397...
- ABL fastboot: `Sending OKAY` then `Writing 'boot_a' FAILED (remote: 'Error flashing partition : Device Error')`.
- Verified from a RAM-booted Linux right after: boot_a full sha256 = 11a3e397... (unchanged, stock), 0 bytes at 60 MiB.
  Nothing was written; no slot attribute update happened (upstream ABL only calls FastbootUpdateAttr after a write).
- Microsoft's ABL fastboot refuses block writes to boot_a. The WOA Dual Boot guide (Install/DualBoot.md l.180-211)
  flashes boot images from **fastbootd** (recovery -> "Enter fastboot" / `adb reboot fastboot`), not ABL fastboot.

## INSTALLED (2026-11-24 19:32, user-approved, fastbootd)

- `fastboot flash boot_a artifacts/release/odm-boot_a-install.img` in fastbootd (`is-userspace: yes`, slot a): OKAY.
- Read back from a RAM-booted Linux: boot_a first 96,243,712 B sha256 = 270676bd... (= install file), AVB footer
  `AVBf` still at the partition end, boot_b unchanged (cf6baf1d... = backup).
- Normal reboot (no PC image), lid open: stock Android 4.14.190, slot _a, orange, adb after 30 s.
- **Untethered Linux:** lid closed -> `adb reboot` -> opened after ~10 s -> menu -> OpenDuo1 Linux -> Debian login +38 s,
  `/dev/sda7`, both DSI `enabled On`, duo-wc active, no failed units. No fastboot buffer existed, so the payload came
  from `part:boot@3c00000` (boot_a @60 MiB).
- Linux -> Android after install: PS_HOLD reset from Debian -> stock Android in ~30 s (lid open).
- Menu entry "Android 12" after install: RebootDevice(NORMAL_MODE) -> stock Android 4.14.190 (lid open). Menu timeout
  (8 s) takes the same path (observed once when the user opened the lid late).

## V2: inverted lid gate + Linux default (RAM test 2026-11-24, `fastboot boot`, zero writes)

`odm-boot_a-install-v2.img` sha256 ff662a6b... (hybrid with gate word kernel+0x50 0x34000045 -> 0x35000045, menu
default openduo1 after 5 s, DrawUI large text, close-lid prompt before Android/Recovery reboots).
- Lid open, no key: menu -> Debian login +38 s (payload read from the installed boot_a @60 MiB).
- Lid closed at kernel entry: stock Android 4.14.190, adb +18 s, no menu.
IMEM retention probe (shared IMEM +0xFF0/0xFF4, magic written from Linux): NOT retained across two resets ->
unusable as a one-shot marker; hence the inverted gate instead of an "always menu + skip once" design.

## V2 INSTALLED (2026-11-24 20:46, user-approved, fastbootd)

- `fastboot flash boot_a artifacts/release/odm-boot_a-install-v2.img`: OKAY. Read-back: 96,243,712 B sha256
  ff662a6b... (= file), AVB footer intact, boot_b unchanged (cf6baf1d...).
- PS_HOLD reset, lid open, no key presses: menu -> Debian login ~52 s after reset, `/dev/sda7`, both DSI enabled,
  duo-wc active. (Untethered: payload from boot_a @60 MiB.)
- Lid closed, PS_HOLD reset from Debian: stock Android 4.14.190 slot _a, adb +27 s, no menu.
- Menu "Qualcomm Bootloader" after install (lid open, user selected): ABL fastboot enumerated 28 s after `adb reboot`.
- Menu "Android Recovery" after install: "CLOSE the Duo now" prompt, closed by the user -> stock Android Recovery
  ("No command" screen, user-reported).
=> All four menu entries, lid-open default (Linux), lid-closed Android and Linux->Android verified on the installed V2.
