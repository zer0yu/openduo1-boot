# License Decision

Decision date: 2026-11-25; decided by the user after review.

The project-authored portion of `openduo1-boot` is licensed under the MIT
License. The root `LICENSE` file contains the MIT text.

## Scope and third-party boundary

The MIT License applies to original boot-manager source, integration glue,
scripts, documentation and state files authored for this repository. It does
not relicense upstream or third-party material, including WOA Project Mu,
EDK II/edk2-msm, BootShim, SimpleInit, firmware, stock images or reference
code. Those components retain their own licenses and notices.

Known upstream facts retained from the pre-decision audit:

- `WOA-Project/mu_andromeda_platforms` declares BSD-2-Clause.
- `edk2-msm` states that code outside `GPLDrivers` is BSD-2-Clause and
  `GPLDrivers` is GPLv2.
- SimpleInit is included under `GPLDrivers/Library/SimpleInit` in `edk2-msm`.

Before distributing a combined binary or source release, the release process
must still inventory which upstream components are copied, linked, embedded in
the firmware image or used only as behavioral references, and include all
required notices. The MIT decision applies to this repository's original work;
it is not a claim that every redistributable artifact is MIT-only.
