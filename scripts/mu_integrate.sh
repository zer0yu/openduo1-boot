#!/bin/bash
# Copy the OBM sources into a writable mu_andromeda_platforms tree and
# apply the DSC/FDF integration described in patches/mu/0001-*.
# Usage: scripts/mu_integrate.sh <path-to-writable-mu_ap>
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
MU="${1:?usage: $0 <mu_andromeda_platforms path>}"
PKG="$MU/Platforms/SurfaceDuo1Pkg"

# 1. copy sources (app + common core); keep layout src/<dir> →
#    Platforms/SurfaceDuo1Pkg/Applications/<dir>
mkdir -p "$PKG/Applications/boot-manager" "$PKG/Applications/common"
cp "$ROOT/src/boot-manager/"*.c "$ROOT/src/boot-manager/"*.inf \
   "$PKG/Applications/boot-manager/"
cp "$ROOT/src/common/"*.c "$ROOT/src/common/"*.h \
   "$PKG/Applications/common/"

# Optional test-only override (hands-free device bisects); production builds
# leave OBM_TEST_DEFAULT_ID unset so the menu defaults to Android after 8 s.
INF="$PKG/Applications/boot-manager/OpenDuo1BootManager.inf"
sed -i.bak -E 's| -DOBM_DEFAULT_ID=[^ ]*||; s| -DOBM_MENU_TIMEOUT=[^ ]*||; s| -DOBM_TEST_STOP_ON_FAIL||; s| -DOBM_LINUX_SOURCE=[^ ]*||' "$INF" && rm -f "$INF.bak"
if [ -n "${OBM_TEST_DEFAULT_ID:-}" ]; then
  sed -i.bak "s|^\(\t\*_\*_\*_CC_FLAGS = -DEDKII_BUILD\)\(.*\)\$|\1 -DOBM_DEFAULT_ID=\\\\\\\"$OBM_TEST_DEFAULT_ID\\\\\\\" -DOBM_MENU_TIMEOUT=\\\\\\\"${OBM_TEST_TIMEOUT:-5}\\\\\\\" -DOBM_TEST_STOP_ON_FAIL -DOBM_LINUX_SOURCE=\\\\\\\"mem:a0480000\\\\\\\"|" "$INF" && rm -f "$INF.bak"
fi

# INF [Sources] reference ../common — app dir is
# Applications/boot-manager, so ../common resolves to
# Applications/common. Good.

# 2. FDF: add our INF after LinuxLoader (idempotent; portable sed)
FDF="$PKG/SurfaceDuo1.fdf"
if ! grep -q "OpenDuo1BootManager.inf" "$FDF"; then
  sed -i.bak \
    's|^\( *INF .*LinuxLoader/LinuxLoader.inf.*\)$|\1\n  INF SurfaceDuo1Pkg/Applications/boot-manager/OpenDuo1BootManager.inf|' \
    "$FDF" && rm -f "$FDF.bak"
fi

# 3. DSC: repoint PcdBootloaderMenuFile to our FILE_GUID (idempotent)
#    DEC declares it under [PcdsFixedAtBuild.common]; a trailing
#    [PcdsFixedAtBuild] block overrides it for this platform.
DSC="$PKG/SurfaceDuo1.dsc"
GUID='{ 0x2A,0x1D,0x4B,0x6F, 0x5E,0x3C,0x91,0x4A, 0xB7,0xD2,0x9E,0x8F,0x0A,0x1B,0x2C,0x3D }'
if ! grep -q "PcdBootloaderMenuFile|$GUID" "$DSC"; then
  cat >> "$DSC" <<EOF

[PcdsFixedAtBuild]
  # OpenDuo1BootManager replaces LinuxLoader as the Bootloader Menu app
  # (FILE_GUID 6f4b1d2a-3c5e-4a91-b7d2-9e8f0a1b2c3d)
  gAndromedaPkgTokenSpaceGuid.PcdBootloaderMenuFile|$GUID
EOF
fi

# 4. DSC: declare the app as a component. FDF INF entries require the
#    module in [Components]; BootLib and its transitive deps are not in
#    the global map, so reuse LinuxLoader's override block verbatim.
if ! grep -q "boot-manager/OpenDuo1BootManager.inf" "$DSC"; then
  cat >> "$DSC" <<'EOF'

[Components.common]
  SurfaceDuo1Pkg/Applications/boot-manager/OpenDuo1BootManager.inf {
    <LibraryClasses>
      DxeServicesTableLib|MdePkg/Library/DxeServicesTableLib/DxeServicesTableLib.inf
      UefiLib|MdePkg/Library/UefiLib/UefiLib.inf
      UefiApplicationEntryPoint|MdePkg/Library/UefiApplicationEntryPoint/UefiApplicationEntryPoint.inf
      CacheMaintenanceLib|ArmPkg/Library/ArmCacheMaintenanceLib/ArmCacheMaintenanceLib.inf
      ArmLib|MdePkg/Library/ArmLib/ArmBaseLib.inf
      BaseLib|MdePkg/Library/BaseLib/BaseLib.inf
      DebugLib|MdePkg/Library/UefiDebugLibConOut/UefiDebugLibConOut.inf
      DevicePathLib|MdePkg/Library/UefiDevicePathLib/UefiDevicePathLib.inf
      HobLib|MdePkg/Library/DxeHobLib/DxeHobLib.inf
      PerformanceLib|MdeModulePkg/Library/DxePerformanceLib/DxePerformanceLib.inf
      DebugPrintErrorLevelLib|MdePkg/Library/BaseDebugPrintErrorLevelLib/BaseDebugPrintErrorLevelLib.inf
      FdtLib|MdePkg/Library/BaseFdtLib/BaseFdtLib.inf
      ArmSmcLib|MdePkg/Library/ArmSmcLib/ArmSmcLib.inf
      AvbLib|QcomModulePkg/Library/avb/AvbLib.inf
      BootLib|QcomModulePkg/Library/BootLib/BootLib.inf
      FastbootLib|QcomModulePkg/Library/FastbootLib/FastbootLib.inf
      LibUfdt|QcomModulePkg/Library/LibUfdt/LibUfdt.inf
      StackCanary|QcomModulePkg/Library/StackCanary/StackCanary.inf
      UbsanLib|QcomModulePkg/Library/UbsanLib/UbsanLib.inf
      Zlib|QcomModulePkg/Library/zlib/zlib.inf
  }
EOF
fi

echo "integrated into $MU"
