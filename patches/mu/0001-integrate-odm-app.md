# Mu integration delta — OpenDuo1BootManager (spec, applied by
# scripts/mu_integrate.sh; not yet a .patch file until baseline FD
# build verifies the exact .dsc/.fdf line numbers at ba161149)

Against mu_andromeda_platforms @ ba1611490866896f0c5267e7babbaa02ea64703e:

1. New directory:
   `Platforms/SurfaceDuo1Pkg/Applications/OpenDuo1BootManager/`
   containing `OpenDuo1BootManager.inf`, `OpenDuo1BootManager.c`, and a
   `common/` copy of `src/common/*.{c,h}` (INF `[Sources]` paths are
   `../common/*.c` relative to the app dir — keep the tree shape:
   `src/` is copied to `Platforms/SurfaceDuo1Pkg/Applications/` so that
   `src/boot-manager/` and `src/common/` land next to each other).

2. `Platforms/SurfaceDuo1Pkg/SurfaceDuo1.fdf`, inside `[FV.FVMAIN]`
   after the `LinuxLoader.inf` line (~line 188), add:

       INF SurfaceDuo1Pkg/Applications/boot-manager/OpenDuo1BootManager.inf

   (LinuxLoader is kept in the image — it remains reachable and the
   diff stays additive.)

3. Repoint the Bootloader Menu app in
   `Platforms/SurfaceDuo1Pkg/SurfaceDuo1.dsc` `[PcdsFixedAtBuild]`:

       gAndromedaPkgTokenSpaceGuid.PcdBootloaderMenuFile|{
         0x2A,0x1D,0x4B,0x6F, 0x5E,0x3C,0x91,0x4A,
         0xB7,0xD2,0x9E,0x8F,0x0A,0x1B,0x2C,0x3D }|VOID*|0x00000a603

   (GUID bytes = our FILE_GUID 6f4b1d2a-3c5e-4a91-b7d2-9e8f0a1b2c3d
   in EFI wire order.) The DEC default stays on LinuxLoader for
   SurfaceDuo2Pkg.

4. Result: Vol-Down+Power at boot → BDS Bootloader Menu option →
   OpenDuo1BootManager (our menu). LinuxLoader/fastboot remains
   reachable through the `bootloader` entry (RebootDevice FASTBOOT →
   ABL fastboot) and could additionally be exposed as an EFI app
   option later.
