#!/bin/bash
# Reproduce the full Epsilon UEFI pipeline inside the mu-build amd64 VM
# (see docs/research/BUILD-ENVIRONMENT.md). Idempotent.
# Usage: scripts/mu_build_all.sh [path-in-vm]
set -euo pipefail
SRC="${1:-/root/src/mu_andromeda_platforms}"

export PATH=/opt/mu-venv/bin:/root/.local/bin:$PATH
export CLANGPDB_BIN=/usr/lib/llvm-18/bin
export CLANGPDB_AARCH64_PREFIX=aarch64-linux-gnu-
export BOARD=SurfaceDuo1
cd "$SRC"

echo "== FD build =="
bash build_fd_epsilon.sh

echo "== appendable payloads =="
bash build_appendable_payload_epsilon.sh

echo "== BootShim =="
bash build_bootshim_epsilon.sh

echo "== boot images =="
bash build_uefi_epsilon.sh
bash build_boot_epsilon.sh

echo "== artifacts =="
find ImageResources/Epsilon Build/SurfaceDuo1Pkg -name "*.fd" -o \
  -name "*.bin" -o -name "*.img" -o -name "*.efi" | \
  xargs -r sha256sum 2>/dev/null | sort
