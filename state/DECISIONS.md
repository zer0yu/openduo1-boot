# Decisions

## Proposed (evidence recorded, pending build/device gates)

-   ADR-0001: **Option A** — new `OpenDuo1BootManager` FFS application
    inside Project Mu reusing `QcomModulePkg` BootLib; registered as
    the `PcdBootloaderMenuFile` target. Fallback: standalone ESP `.efi`
    → ABL `fastboot boot` Linux image path. See
    `docs/decisions/ADR-0001-BOOT-MANAGER.md`.
-   Linux handoff (ADR-0002): MVP = `bootlinux` on an Android-format
    Linux image (linuxduobench-proven pattern); EFI-stub + FDT table
    install deferred until that works.
-   One-shot state (ADR-0003): UEFI `BootNext` ruled out (emulated
    variables); ESP absent, IMEM not retained — resolved by the
    inverted lid gate (see Decided).
## Pending

-   ADR-0005: Project license (leaning BSD-2-Clause to match Mu;
    blocked on final reuse audit).

## Decided (small, evidence-backed)

-   Do not modify `LinuxLoader.c` upstream file; add a parallel app
    and repoint `PcdBootloaderMenuFile` — keeps upstream diff minimal.
-   SimpleInit: reference only for MVP (GPL/LGPL + huge dep stack);
    no code copy.
-   nabu retained-RAM marker: reference only; not applicable without
    Epsilon proof.
-   Kernel-shim gate (confirmed 2026-11-24): TLMM GPIO 121
    (`0x03D79004` bit0) = lid/hall sensor. V2 inverts the gate by one
    instruction: lid open → menu (Linux default 5 s), lid closed →
    Android. Upstream gate mechanics otherwise unchanged.
-   One-shot switching (ADR-0003): resolved by the inverted lid gate —
    no ESP exists, UEFI variables are emulated and IMEM is not retained
    across resets (device probe), so no marker mechanism is usable or
    needed.
-   Payload storage (ADR-0004): device GPT has no ESP; the Linux image
    is embedded in `boot_<active>` at `0x3C00000` and read via the
    `part:` loader; `mem:` RAM scan kept as the debug fallback.
-   Build host: `mu-build` OrbStack amd64 VM — bit-reproducible build
    verified (EVIDENCE-LOG 2026-11-23).

Do not mark a decision final until evidence and alternatives are
recorded.
