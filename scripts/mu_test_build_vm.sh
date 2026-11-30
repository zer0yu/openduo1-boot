#!/bin/bash
# test build: menu defaults to Linux after 5 s; writes /tmp/mu_test_build.log in the VM
set -u
cd /root/src/mu_andromeda_platforms
export PATH=/opt/mu-venv/bin:/root/.local/bin:$PATH CLANGPDB_BIN=/usr/lib/llvm-18/bin CLANGPDB_AARCH64_PREFIX=aarch64-linux-gnu- BOARD=SurfaceDuo1
bash build_fd_epsilon.sh > /tmp/fd.log 2>&1
echo "fd rc=$?"
grep -E "error:|Build failed|PROGRESS - " /tmp/fd.log | grep -v -i "Werror" | tail -5
bash build_appendable_payload_epsilon.sh >/dev/null 2>&1 && bash build_uefi_epsilon.sh >/dev/null 2>&1 && bash build_boot_epsilon.sh >/dev/null 2>&1
sha256sum ImageResources/Epsilon/uefi_nosb.img Build/SurfaceDuo1Pkg/RELEASE_CLANGPDB/AARCH64/OpenDuo1BootManager.efi
echo BUILD-DONE
