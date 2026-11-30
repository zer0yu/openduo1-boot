# Risks

Updated 2026-11-24: statuses synced with EVIDENCE-LOG / STATUS §00 (V2 installed and verified).

| ID | Risk | Impact | Mitigation | Status |
|---|---|---|---|---|
| R-01 | Invalid boot image or UEFI payload prevents normal boot | Critical | Preserve originals; `fastboot boot` RAM tests before any write | Mitigated — install verified byte-for-byte; rollback path (stock boot.img via fastbootd) documented and tested |
| R-02 | Bootloader unlock wipes user data | High | Verify backups before unlock; user performs official confirmation | Closed — device already unlocked (orange), user-controlled |
| R-03 | Project Mu build is x86_64 Linux only | Medium | Test OrbStack amd64; use x86_64 Linux if needed | Mitigated — `mu-build` OrbStack amd64 VM is the build path (bit-reproducible) |
| R-04 | Windows boot support does not prove Linux EFI handoff | High | Dedicated Epsilon Linux EFI proof | Closed — Debian 00115-v4 boots 10/10 via UEFI on device (display-off fix) |
| R-05 | SimpleInit protocols may not match Project Mu | High | Compare protocols before integration | Mitigated — SimpleInit kept reference-only (new OBM app inside Mu) |
| R-06 | SimpleInit GPLv2 may affect project license | High | License audit before reuse | Open — LICENSE-AUDIT.md done; ADR-0005 license pick still pending |
| R-07 | Android OTA changes stock boot image | High | Versioned image manifest and rebuild procedure | Open — OTA would switch slots and drop the menu; documented in INSTALL.md caveats (user states Android is final) |
| R-08 | ESP/RootFS may require GPT changes | Critical | Read-only inventory; separate approval gate | Closed — no ESP on device; payload embedded in boot_a, GPT untouched |
| R-09 | One-shot marker can create a boot loop if not consumed | High | Consume before handoff; test stale/corrupt state | Closed — design dropped; IMEM not retained across resets, inverted lid gate used instead |
| R-10 | Shim gate GPIO identity not confirmed (hall/fold vs key) | Medium | Confirm register target on device; keep WOA gate unchanged | Closed — TLMM GPIO 121 = lid/hall sensor, device-verified |
| R-11 | ESP may not exist on Duo 1 GPT | High | Device GPT probe (read-only); partition-free config fallback | Closed — confirmed no ESP; compiled-in entries + `part:` loader |
| R-12 | amd64 build under OrbStack too slow for toolchain | Medium | Pinned container vs dedicated x86_64 host | Mitigated — VM validated, slower but functional |
| R-13 | LinuxLoader hardcodes fastboot menu | Low | Parallel app + repoint `PcdBootloaderMenuFile` | Mitigated |

## Residual operational notes

- `reboot` hangs on this phone — Linux → Android is a PS_HOLD write or a power-cycle (known hardware quirk, documented in INSTALL.md).
- Debian USB gadget is ACM+ECM; macOS has no ECM driver — serial or Wi-Fi for host access.
- Menu legibility relies on DrawUI-scaled text (SetMode garbles the panel); font size pending user judgement.
