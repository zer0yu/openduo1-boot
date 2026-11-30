# Build Environment

Status: **validated amd64 VM path** (2026-11-23). Baseline firmware
build **succeeded**; integrated build with `OpenDuo1BootManager` also
succeeded (see "Build results" below).

## Host

- macOS, Apple Silicon (`arm64`), OrbStack (`rosetta: true`, 8 cores,
  12 GiB).
- Native Docker arch: `linux/arm64`.

## Findings

| Test | Result |
|---|---|
| `linux/amd64` container `uname -m` | `x86_64` — works |
| amd64 **container** apt install | Works but very slow for full toolchains (dpkg postinst under translation; killed at >15 min for a large set; small pkgs ~minutes) |
| amd64 **OrbStack machine** (`orbctl create ubuntu:noble --arch amd64 mu-build`) | Works, usable speed |
| Root cause of slowness | **IPv6 timeouts** to archive.ubuntu.com (`IP: 2001:2::f6`), not CPU — `apt -o Acquire::ForceIPv4=true` restores normal speed (build-essential in ~67 s) |
| GitHub HTTPS from VM | Fast (~1.5 s) — submodule/stuart fetches unaffected |

Decision: build inside the **`mu-build` amd64 VM** (Ubuntu 24.04).
The workspace is rsync-copied to VM-local ext4 (`/root/src/…`) because
the `/Users` VirtioFS mount is case-insensitive APFS — EDK2 expects a
case-sensitive FS.

## Pinned VM toolchain (installed 2026-11-23)

| Tool | Version | Source |
|---|---|---|
| Ubuntu | noble 24.04, amd64 | OrbStack image |
| clang/LLVM | 18.1.3 (`/usr/lib/llvm-18/bin`) | apt `clang llvm lld` |
| aarch64 gcc | 13.3.0 | apt `gcc-aarch64-linux-gnu` |
| python | 3.12.3 + venv `/opt/mu-venv` | apt `python3.12` |
| dotnet SDK | 8.0.134 (nuget shim backend) | apt `dotnet-sdk-8.0` |
| uv | latest astral installer | `/root/.local/bin/uv` |
| python pkgs | `pip-requirements.txt` @ upstream pin | uv pip install |
| nuget/mono | upstream shim from `build_setup.sh` | `/usr/local/bin/nuget` |

Env used for the build (`/root/mu_build.sh`):

```
PATH=/opt/mu-venv/bin:/root/.local/bin:$PATH
CLANGPDB_BIN=/usr/lib/llvm-18/bin
CLANGPDB_AARCH64_PREFIX=aarch64-linux-gnu-
BOARD=SurfaceDuo1
python3 Platforms/AndromedaPkg/PlatformBuild.py --setup/--update/-t RELEASE
```

## Reproducing from scratch

```sh
orbctl create ubuntu:noble --arch amd64 mu-build
orb -m mu-build -u root bash
# inside:
apt-get -o Acquire::ForceIPv4=true update
apt-get -o Acquire::ForceIPv4=true install -y git python3 python3-venv \
  python3-pip uuid-dev clang llvm lld gcc-aarch64-linux-gnu \
  ca-certificates curl unzip make dotnet-sdk-8.0 \
  device-tree-compiler acpica-tools nasm
cp -a <repo clone> /root/src/mu_andromeda_platforms
cd /root/src/mu_andromeda_platforms && bash build_setup.sh   # nuget/mono shims
# venv: pip install -r pip-requirements.txt  (uv or pip)
# build_fd_epsilon.sh / build_appendable_payload_epsilon.sh /
# build_bootshim_epsilon.sh / build_uefi_epsilon.sh
```

## Build results (2026-11-23, VM `/root/src/mu_andromeda_platforms` @ `ba16114`)

Baseline (unmodified upstream), 308 modules, `PROGRESS - Success`:

| Artifact | Size | SHA-256 |
|---|---|---|
| `SM8150_EFI.fd` | 3,076,096 (0x2EF000) | `cea0f8b2b48e36fcc1e3c12110c3e52c8056abd619ba05cf2e7e511aefc7d846` |
| `UefiPlatEpsilon.bin` | 3,145,728 (3 MiB) | `34eb50897d85310b8d894e0098671538d9052901679faff26d7bdb429b726fa3` |
| `uefi.payload.bin` | 3,145,840 | `3d30a5c92857c9832c58d6aa830876d4db3b547251c779adb9999d6c754ea3ca` |
| `boot.payload.bin` | 38,262,800 | `40ccc0e410e4c6cf85e759b0600b55d15388eb795917538dba29264b35175256` |
| `uefi.img` (v2,page4096) | 19,218,432 | `3c24891d8efeba9ad7aaaf30f615033939aa05f404d13a13387005b88a4e01d5` |
| `uefi_nosb.img` | 19,218,432 | `8e1706c90c00959e55ae78864e7e2fa0b0c3b6d3c0cf170c41982e691f4a27b2` |
| `boot.img` (v2,page4096) | 54,333,440 | `bc340ee14b89795c545fb8fa5ded9a416e32b9c2f19185f68719f3e67a9429de` |
| `boot_nosb.img` | 54,333,440 | `cadd69ccb354a2961787f52ca4d062940b625cde74c64ea041fdfc359e71f18a` |
| `BootShim.Epsilon.bin` | 112 | `e735c65c6661888662823040e1b69e5293a7555e45932c401e7ad1ce7ae71ff0` |
| `BootConfigShim.bin` | 4,096 | `fe8764f6564ee8930dbb93e9fe200605df54445be406463d8ff874d5b299bd75` |

Integrated tree (`mu_integrate.sh` applied; FDF + DSC component +
`PcdBootloaderMenuFile` → `6f4b1d2a-…` — verified in `BootMenu`
`AutoGen.c`). Final build includes the real ESP→`BootInfo.Images[0]`
staging path (mirrors `fastboot boot` in `FastbootCmds.c`):

| Artifact | SHA-256 |
|---|---|
| `SM8150_EFI.fd` | `87f084037efe0f8c42214dd25f0038bc0b02b7f5d949d8fb9518021d13918210` |
| `uefi.img` | `a07e18d2799b8f0bc2560564b78d9f97cac41434204abc0c18c53c799271ef1c` |
| `uefi_nosb.img` | `8d83d732b4d2c052084baad08c4d8c8529277ae363dbb84004cc188d9c1ed630` |
| `boot.img` | `e6a115b067ee8af814d0754b996a4619093e7315c7542f465e75ad9d00866a8a` |
| `boot_nosb.img` | `0de970e613ec3011c0476e150bcf740eb44b48f9865f3bb55cb1f945a492cfdc` |
| `OpenDuo1BootManager.efi` | `5a87558b1866a909d240b7d461e8c914ff9aca360d2f075cbaa6838f81e83f6b` |

*(hashes below = build 2, after default-cfg fix to `esp:` linux source)*

**Reproducibility verified 2026-11-23**: full pipeline re-run
(`build_fd_epsilon.sh` + payload/shim/image scripts) produced
bit-for-bit identical `SM8150_EFI.fd`, `uefi.img`, `uefi_nosb.img`,
`boot.img`, `boot_nosb.img` — hashes match the table above. The build
is deterministic on this toolchain pin (LLVM 18 + aarch64-gcc 13.3,
mu-build amd64 VM).

Images also kept on the host at `artifacts/integrated/` (gitignored).
`*.ffs` present in FVMAIN; `.efi` 150,528 B.
Known build caveats found during integration:

- FDF `INF` entries require the module in DSC `[Components]`;
  `QcomCommonPkg.dsc.inc` carries LinuxLoader's `<LibraryClasses>`
  override block — our app reuses it verbatim.
- `BaseFdtLib/LibFdtSupport.h` (reached via `BootLinux.h`) predefines
  libc-name macros; `obm_libc.h` must `#undef` before redefining.
- Mu BaseLib has **no** `AsciiStrChr`; `AsciiStrToUnicodeStrS` is
  (Source, Destination, DestMax) — source first.
- `IsABRetryCountUpdateRequired()` is an app-side BootLib hook
  (defined in LinuxLoader.c upstream). We define it `return FALSE`
  — consistent with the no-write policy (no A/B retry metadata).

## Alternatives (documented, not chosen)

- amd64 docker container on OrbStack: correct but slower for
  package-heavy setup; keep for later pinned-image reproducibility.
- Dedicated x86_64 host/runner: unnecessary so far — revisit if the
  emulated build proves unstable.
- Native arm64 build: **rejected by upstream README** (x86_64 only;
  nuget extdeps ship x86_64 binaries).
