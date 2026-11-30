/*
 * OpenDuo1 Boot Manager - UEFI application for Surface Duo 1 (Epsilon).
 *
 * Menu: Android (default) / OpenDuo1 Linux / Recovery / Bootloader.
 * Input: Vol-Up/Down navigate, Power select - same contract as the
 * Qualcomm fastboot menu (GetKeyPress SCAN_UP/DOWN/SUSPEND via
 * SimpleTextInputEx, driven by QcomButtonDxe).
 *
 * Config: \EFI\openduo1\entries.cfg on the first FAT filesystem found,
 * otherwise the compiled-in DEFAULT_CFG below. A one-shot target may be
 * requested through \EFI\openduo1\oneshot (consumed, then ignored).
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */
#include <Uefi.h>
#include <Guid/FileInfo.h>
#include <Library/BaseLib.h>
#include <Library/BaseMemoryLib.h>
#include <Library/DebugLib.h>
#include <Library/MemoryAllocationLib.h>
#include <Library/PrintLib.h>
#include <Library/TimerLib.h>
#include <Library/UefiApplicationEntryPoint.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Library/UefiLib.h>
#include <Protocol/BlockIo.h>
#include <Protocol/LoadedImage.h>
#include <Protocol/SimpleFileSystem.h>
#include <Protocol/SimpleTextInEx.h>
#include <Protocol/PciIo.h>
#include <Protocol/GraphicsOutput.h>
#include <Protocol/UsbIo.h>
#include <Protocol/EFIUsbfnIo.h>

#include <Library/KeyPad.h>           /* GetKeyPress */
#include <Library/ShutdownServices.h> /* RebootDevice, *_MODE */
#include <Library/BootLinux.h>        /* BootInfo, BootLinux */
#include <Library/VerifiedBoot.h>     /* LoadImageAndAuth */
#include <Library/PartitionTableUpdate.h>
#include <Library/DeviceInfo.h>
#include <Library/Board.h>
#include <Library/DrawUI.h>       /* DrawMenu: scaled HII fonts */
#include <Library/LinuxLoaderLib.h> /* GetBlkIOHandles */

#include "../common/obm.h"
#include "../common/entries.h"
#include "../common/menu.h"
#include "../common/loadplan.h"
#include "../common/bootimg.h"

#define OBM_CFG_PATH     L"\\EFI\\openduo1\\entries.cfg"
#define OBM_ONESHOT_PATH L"\\EFI\\openduo1\\oneshot"
#define OBM_LINUX_PATH   L"\\EFI\\openduo1\\linux.img"
#define OBM_KEY_POLL_MS  50

/* Production default (inverted lid gate, 2026-11-24): the menu appears on every normal power-on
   and starts Linux after 5 s; Android boots natively when the Duo is closed at power-on. Test builds may override with
   -DOBM_DEFAULT_ID=\"openduo1\" -DOBM_MENU_TIMEOUT=\"5\" (hands-free bisects). */
#ifndef OBM_DEFAULT_ID
#define OBM_DEFAULT_ID     "openduo1"
#endif
/* Untethered layout: the Linux boot image sits at 60 MiB inside boot_<active slot>,
   after the hybrid Android+UEFI image (~54 MB) and clear of the AVB footer at the end. */
#ifndef OBM_LINUX_SOURCE
#define OBM_LINUX_SOURCE   "part:boot@3c00000|mem:a0480000"
#endif
#ifndef OBM_MENU_TIMEOUT
#define OBM_MENU_TIMEOUT   "5"
#endif

/* Used when no entries.cfg is readable (no ESP yet / parse error). */
STATIC CONST CHAR8 DEFAULT_CFG[] =
  "[menu]\ndefault = " OBM_DEFAULT_ID "\ntimeout = " OBM_MENU_TIMEOUT "\n"
  "[entry]\nid = android\nlabel = Android 12\n"
  "loader = bootlinux\nsource = boot_a\nfallback = bootloader\n"
  "[entry]\nid = openduo1\nlabel = OpenDuo1 Linux\n"
  "loader = bootlinux\nsource = " OBM_LINUX_SOURCE "\n"
  "fallback = android\n"
  "[entry]\nid = recovery\nlabel = Android Recovery\n"
  "loader = reset\nargs = RECOVERY_MODE\nfallback = bootloader\n"
  "[entry]\nid = bootloader\nlabel = Qualcomm Bootloader\n"
  "loader = reset\nargs = FASTBOOT_MODE\nfallback = android\n";

/* ------------------------------------------------------------------ */
/* ESP file helpers                                                    */
/* ------------------------------------------------------------------ */

STATIC EFI_STATUS
ObmReadEspFile (IN CHAR16 *Path, OUT VOID **Buf, OUT UINTN *Len)
{
  EFI_STATUS                       Status;
  EFI_HANDLE                       *Handles = NULL;
  UINTN                            Count = 0, i;
  EFI_SIMPLE_FILE_SYSTEM_PROTOCOL  *Fs;
  EFI_FILE_PROTOCOL                *Root = NULL, *File = NULL;

  *Buf = NULL; *Len = 0;
  Status = gBS->LocateHandleBuffer (ByProtocol,
                                    &gEfiSimpleFileSystemProtocolGuid,
                                    NULL, &Count, &Handles);
  if (EFI_ERROR (Status) || Count == 0) return EFI_NOT_FOUND;

  for (i = 0; i < Count; i++) {
    Status = gBS->HandleProtocol (Handles[i],
                                  &gEfiSimpleFileSystemProtocolGuid,
                                  (VOID **)&Fs);
    if (EFI_ERROR (Status)) continue;
    Status = Fs->OpenVolume (Fs, &Root);
    if (EFI_ERROR (Status)) continue;
    Status = Root->Open (Root, &File, Path, EFI_FILE_MODE_READ, 0);
    if (!EFI_ERROR (Status)) break;
    File = NULL;
  }
  if (!File) { if (Handles) FreePool (Handles); return EFI_NOT_FOUND; }

  /* size via GetInfo */
  {
    UINTN InfoSize = SIZE_OF_EFI_FILE_INFO + 512;
    EFI_FILE_INFO *Info = AllocateZeroPool (InfoSize);
    if (!Info) { File->Close (File); FreePool (Handles);
                 return EFI_OUT_OF_RESOURCES; }
    Status = File->GetInfo (File, &gEfiFileInfoGuid, &InfoSize, Info);
    if (EFI_ERROR (Status)) { FreePool (Info); File->Close (File);
      FreePool (Handles); return Status; }
    *Len = (UINTN)Info->FileSize;
    FreePool (Info);
  }

  *Buf = AllocateZeroPool (*Len + 1); /* NUL pad for parser */
  if (!*Buf) { File->Close (File); FreePool (Handles);
               return EFI_OUT_OF_RESOURCES; }
  Status = File->Read (File, Len, *Buf);
  File->Close (File);
  FreePool (Handles);
  return Status;
}

/* ------------------------------------------------------------------ */
/* Input                                                               */
/* ------------------------------------------------------------------ */

STATIC obm_key_t
ObmMapKey (UINT32 ScanCode)
{
  switch (ScanCode) {
  case SCAN_UP:      return OBM_KEY_UP;
  case SCAN_DOWN:    return OBM_KEY_DOWN;
  case SCAN_SUSPEND: return OBM_KEY_CONFIRM; /* power button */
  default:           return OBM_KEY_NONE;
  }
}

/* Eat queued repeats: QcomButtonDxe keeps reporting while a key is
   held, which made the cursor race on device (2026-11-24 test). */
STATIC VOID
ObmDrainKeys (VOID)
{
  UINT32 Scan;
  do { Scan = SCAN_NULL; GetKeyPress (&Scan); } while (Scan != SCAN_NULL);
}

/* ------------------------------------------------------------------ */
/* Rendering (text-mode MVP; DrawUI upgrade is a later phase)          */
/* ------------------------------------------------------------------ */

/* Large text through BootLib DrawUI (scaled HII system fonts, the same renderer as the
   Qualcomm fastboot menu). ConOut text is unreadably small on the Duo panel and SetMode()
   garbles it (device evidence 2026-11-24). Falls back to ConOut if HII fonts are missing. */
STATIC BOOLEAN mObmBigText = TRUE;

STATIC VOID
ObmLine (UINT32 *Y, CONST CHAR8 *Text, UINT32 Scale, UINT32 Fg, UINT32 Bg)
{
  MENU_MSG_INFO M;
  UINT32        H = 0;

  SetMenuMsgInfo (&M, (CHAR8 *)Text, Scale, Fg, Bg, COMMON, *Y, NOACTION);
  if (EFI_ERROR (DrawMenu (&M, &H)) || H == 0) { mObmBigText = FALSE; return; }
  *Y += H;
}

STATIC VOID ObmAskToCloseLid (CONST CHAR8 *What);

STATIC VOID
ObmDraw (obm_menu_t *M)
{
  CONST obm_menu_cfg_t *C = M->cfg;
  UINTN  i;
  UINT32 Y = 0;
  CHAR8  Buf[MAX_MSG_SIZE];

  gST->ConOut->ClearScreen (gST->ConOut);
  if (mObmBigText) {
    ObmLine (&Y, "OpenDuo1 Boot Manager", BIG_FACTOR, BGR_YELLOW, BGR_BLACK);
    ObmLine (&Y, "Vol Up/Down: move  Power: select", COMMON_FACTOR, BGR_SILVER, BGR_BLACK);
    ObmLine (&Y, " ", COMMON_FACTOR, BGR_WHITE, BGR_BLACK);
    for (i = 0; mObmBigText && i < C->count; i++) {
      if (!C->entries[i].enabled) continue;
      AsciiSPrint (Buf, sizeof (Buf), "%a %a", (i == M->index) ? ">" : " ", C->entries[i].label);
      ObmLine (&Y, Buf, BIG_FACTOR, (i == M->index) ? BGR_BLACK : BGR_WHITE,
               (i == M->index) ? BGR_WHITE : BGR_BLACK);
    }
    AsciiSPrint (Buf, sizeof (Buf), "Default: %a in %u s", C->default_id, (UINTN)(M->remain_ms / 1000));
    ObmLine (&Y, " ", COMMON_FACTOR, BGR_WHITE, BGR_BLACK);
    ObmLine (&Y, Buf, COMMON_FACTOR, BGR_SILVER, BGR_BLACK);
    if (mObmBigText) return;
    gST->ConOut->ClearScreen (gST->ConOut);
  }
  Print (L"OpenDuo1 Boot Manager\n");
  Print (L"Volume Up/Down: move   Power: select\n\n");
  for (i = 0; i < C->count; i++) {
    if (!C->entries[i].enabled) continue;
    Print (L"%a %a\n", (i == M->index) ? "=>" : "  ", C->entries[i].label);
  }
  Print (L"\nDefault: %a in %u s\n", C->default_id, (UINTN)(M->remain_ms / 1000));
}

/* BootLib hook (defined by the consumer app upstream, cf. LinuxLoader.c):
   we never manage A/B retry metadata, so no update is ever required. */
BOOLEAN
IsABRetryCountUpdateRequired (VOID)
{
  return FALSE;
}

/* ------------------------------------------------------------------ */
/* Entry dispatch                                                      */
/* ------------------------------------------------------------------ */

STATIC UINT8
ObmResetReason (CONST CHAR8 *Args)
{
  if (!AsciiStrCmp (Args, "RECOVERY_MODE")) return RECOVERY_MODE;
  if (!AsciiStrCmp (Args, "FASTBOOT_MODE")) return FASTBOOT_MODE;
  return NORMAL_MODE;
}

/* Hand a RAM-resident Android v0-2 boot image to BootLinux — the no-auth
   equivalent of LoadImageAndAuth. This FV ships no producer of
   gEfiQcomVerifiedBootProtocolGuid, so VBCommonInit inside
   LoadImageAndAuth* always fails (EFI_NOT_FOUND) on Epsilon (device
   evidence 2026-11-24). Safe: the device must already be unlocked for our
   image to run at all. Buf is never freed here: it may be pool memory
   (partition read) or our own embedded kernel section (mem: source). */
#ifdef OBM_QUIESCE_DMA
/* Stop bus masters Mu leaves running before ExitBootServices, as Qualcomm's own
   fastboot-boot path does (FastbootUsbDeviceStop before BootLinux). Mu loads the
   Windows-oriented USB stack (UsbfnDwc3Dxe, XhciDxe, UsbConfigDxe); a controller still
   doing DMA after handoff would corrupt RAM the kernel already owns. */
STATIC VOID
ObmQuiesceDma (VOID)
{
  EFI_HANDLE            *H;
  UINTN                 N, i, Ok;
  EFI_USBFN_IO_PROTOCOL *Fn;
  STATIC EFI_GUID       *Bus[] = { &gEfiUsbIoProtocolGuid, &gEfiPciIoProtocolGuid };
  UINTN                 b;

  if (!EFI_ERROR (gBS->LocateHandleBuffer (ByProtocol, &gEfiUsbfnIoProtocolGuid,
                                           NULL, &N, &H))) {
    for (i = Ok = 0; i < N; i++)
      if (!EFI_ERROR (gBS->HandleProtocol (H[i], &gEfiUsbfnIoProtocolGuid,
                                           (VOID **)&Fn)) &&
          !EFI_ERROR (Fn->StopController (Fn)))
        Ok++;
    Print (L"  usbfn: %u controller(s), %u stopped\n", N, Ok);
    FreePool (H);
  }
  for (b = 0; b < ARRAY_SIZE (Bus); b++) {
    if (EFI_ERROR (gBS->LocateHandleBuffer (ByProtocol, Bus[b], NULL, &N, &H)))
      continue;
    for (i = Ok = 0; i < N; i++)
      if (!EFI_ERROR (gBS->DisconnectController (H[i], NULL, NULL)))
        Ok++;
    Print (L"  %a: %u handle(s), %u disconnected\n", b ? "pci" : "usb", N, Ok);
    FreePool (H);
  }
}
#endif

/* Describe the framebuffer Mu's display engine is still scanning out as a
   simple-framebuffer plus a no-map reservation, in a copy of the image's DTB.
   Without it Linux treats that memory (0x80600000) as ordinary RAM while the
   display keeps reading it, and nothing prints before msm_dpu takes over.
   Returns a new buffer (or the original one if GOP/DTB are unavailable). */
STATIC VOID *
ObmAddSimpleFb (VOID *Buf, UINTN *Len)
{
  EFI_GRAPHICS_OUTPUT_PROTOCOL *Gop;
  obm_boot_img_t                Img;
  UINT64                        Base, Size, Reg[2];
  UINT32                        W, H, Stride, Extra = 8192;
  UINTN                         NewLen, Pages;
  UINT8                         *New;
  VOID                          *Dtb;
  INT32                         Chosen, Rsv, Node;
  CHAR8                         Name[48];
  CONST CHAR8                   *Fmt;

  if (EFI_ERROR (gBS->LocateProtocol (&gEfiGraphicsOutputProtocolGuid, NULL, (VOID **)&Gop)) ||
      obm_bootimg_parse (Buf, *Len, &Img) != OBM_OK || Img.dtb_size == 0 ||
      Img.dtb_off + Img.dtb_size > *Len) {
    Print (L"  simplefb: skipped (no GOP or no DTB)\n");
    return Buf;
  }
  Base   = Gop->Mode->FrameBufferBase;
  Size   = ALIGN_VALUE (Gop->Mode->FrameBufferSize, EFI_PAGE_SIZE);
  W      = Gop->Mode->Info->HorizontalResolution;
  H      = Gop->Mode->Info->VerticalResolution;
  Stride = Gop->Mode->Info->PixelsPerScanLine * 4;
  Fmt    = (Gop->Mode->Info->PixelFormat == PixelRedGreenBlueReserved8BitPerColor)
             ? "a8b8g8r8" : "a8r8g8b8";
  Print (L"  gop fb %lx+%lx %ux%u stride %u fmt %d\n", Base, Size, W, H, Stride,
         (INTN)Gop->Mode->Info->PixelFormat);

  /* the parser (and BootLinux) treat every section as page-padded */
  NewLen = (UINTN)Img.dtb_off + ALIGN_VALUE (Img.dtb_size + Extra, Img.page_size);
  Pages  = EFI_SIZE_TO_PAGES (NewLen);
  New    = AllocatePages (Pages);
  if (!New) return Buf;
  ZeroMem (New, EFI_PAGES_TO_SIZE (Pages));
  CopyMem (New, Buf, (UINTN)Img.dtb_off);
  Dtb = New + Img.dtb_off;
  if (fdt_open_into ((UINT8 *)Buf + Img.dtb_off, Dtb, (INT32)(Img.dtb_size + Extra)) != 0) goto Fail;

  Reg[0] = cpu_to_fdt64 (Base);
  Reg[1] = cpu_to_fdt64 (Size);
  AsciiSPrint (Name, sizeof (Name), "framebuffer@%lx", Base);

  Rsv = fdt_path_offset (Dtb, "/reserved-memory");
  if (Rsv < 0) goto Fail;
  Node = fdt_add_subnode (Dtb, Rsv, Name);
  if (Node < 0 || fdt_setprop (Dtb, Node, "reg", Reg, sizeof (Reg)) != 0 ||
      fdt_setprop (Dtb, Node, "no-map", NULL, 0) != 0) goto Fail;

  Chosen = fdt_path_offset (Dtb, "/chosen");
  if (Chosen < 0) goto Fail;
  Node = fdt_add_subnode (Dtb, Chosen, Name);
  if (Node < 0) goto Fail;
  {
    UINT32 Wb = cpu_to_fdt32 (W), Hb = cpu_to_fdt32 (H), Sb = cpu_to_fdt32 (Stride);
    if (fdt_setprop (Dtb, Node, "compatible", "simple-framebuffer", sizeof ("simple-framebuffer")) ||
        fdt_setprop (Dtb, Node, "reg", Reg, sizeof (Reg)) ||
        fdt_setprop (Dtb, Node, "width", &Wb, 4) ||
        fdt_setprop (Dtb, Node, "height", &Hb, 4) ||
        fdt_setprop (Dtb, Node, "stride", &Sb, 4) ||
        fdt_setprop (Dtb, Node, "format", Fmt, (UINT32)AsciiStrSize (Fmt)) ||
        fdt_setprop (Dtb, Node, "status", "okay", sizeof ("okay")))
      goto Fail;
  }
  /* v2 header: dtb is the last section, so only dtb_size changes */
  ((obm_boot_hdr_v2_t *)(New + sizeof (obm_boot_hdr_v0_t) + sizeof (obm_boot_hdr_v1_t)))->dtb_size =
    Img.dtb_size + Extra;
  *Len = NewLen;
  Print (L"  simplefb: added %a (dtb %u -> %u)\n", Name, Img.dtb_size, Img.dtb_size + Extra);
  return New;
Fail:
  Print (L"  simplefb: DTB edit failed, booting unmodified\n");
  FreePages (New, Pages);
  return Buf;
}

/* Power the display down through Mu DisplayDxe's own Display Power State protocol
   before handoff. Device evidence 2026-11-24: Linux boots 6/6 via ABL but ~50 % via
   Mu, and 10/10 via Mu with msm.modeset=0 - the hang is msm_dpu taking over the
   pipeline DisplayDxe leaves running (left on for Windows). With the panel off, msm
   initialises from a cold state as it does after ABL. The GUID is present in the
   DisplayDxe binary; there is no public header, so call as (This, 1, 1): 1 = Off for
   the two-argument (This, State) form, the extra argument is ignored. */
typedef EFI_STATUS (EFIAPI *OBM_DISPLAY_SET_POWER)(VOID *This, UINTN A, UINTN B);
typedef struct { UINT32 Revision; OBM_DISPLAY_SET_POWER SetDisplayPowerState; } OBM_DISPLAY_POWER_PROTOCOL;
STATIC EFI_GUID mObmDisplayPowerGuid =
  { 0xf352021d, 0x9593, 0x4432, { 0xbf, 0x04, 0x67, 0xb9, 0xf3, 0xb7, 0x60, 0x08 } };

STATIC VOID
ObmDisplayOff (VOID)
{
  OBM_DISPLAY_POWER_PROTOCOL *Dp;
  EFI_STATUS                 Status;

  if (EFI_ERROR (gBS->LocateProtocol (&mObmDisplayPowerGuid, NULL, (VOID **)&Dp))) {
    Print (L"  display power protocol: not found\n");
    return;
  }
  Print (L"  display power protocol rev %x: turning display off\n", Dp->Revision);
  MicroSecondDelay (500000);           /* let the user read the log first */
  Status = Dp->SetDisplayPowerState (Dp, 1, 1);
  DEBUG ((DEBUG_INFO, "OBM: SetDisplayPowerState(off) = %r\n", Status));
}

STATIC EFI_STATUS
ObmBootStaged (VOID *Buf, UINTN Len)
{
  BootInfo       Info;
  obm_boot_img_t Img;

  if (obm_bootimg_parse (Buf, Len, &Img) != OBM_OK) return EFI_LOAD_ERROR;
  if (Img.header_version >= 3) return EFI_UNSUPPORTED;
#ifndef OBM_NO_SIMPLEFB
  Buf = ObmAddSimpleFb (Buf, &Len);
  if (obm_bootimg_parse (Buf, Len, &Img) != OBM_OK) return EFI_LOAD_ERROR;
#endif

  ZeroMem (&Info, sizeof (Info));
  Info.HeaderVersion         = Img.header_version;
  Info.Images[0].ImageBuffer = Buf;
  Info.Images[0].ImageSize   = Len;
  Info.Images[0].Name        = "boot";
  Info.NumLoadedImages       = 1;
  Info.MultiSlotBoot         =
    PartitionHasMultiSlot ((CONST CHAR16 *)L"boot");
  Info.BootIntoRecovery      = FALSE;
#ifdef OBM_QUIESCE_DMA
  ObmQuiesceDma ();
#endif
#ifndef OBM_NO_DISPLAY_OFF
  ObmDisplayOff ();
#endif
  SetBootDevImage ();
  BootLinux (&Info);            /* does not return on success */
  return EFI_DEVICE_ERROR;
}

STATIC EFI_STATUS
ObmBootPartition (CONST CHAR16 *Pname)
{
  EFI_STATUS Status;
  VOID      *HdrBuf = NULL, *ImgBuf = NULL;
  UINT32     HdrSize = 0, Actual = 0, PageSize = 0;

  Print (L"  load header %s\n", Pname);
  Status = LoadImageHeader ((CHAR16 *)Pname, &HdrBuf, &HdrSize);
  if (EFI_ERROR (Status)) { Print (L"  LoadImageHeader: %r\n", Status);
                            return Status; }
  Status = CheckImageHeader (HdrBuf, HdrSize, NULL, 0,
                             &Actual, &PageSize, FALSE);
  FreePool (HdrBuf);
  if (EFI_ERROR (Status)) { Print (L"  CheckImageHeader: %r\n", Status);
                            return Status; }
  Print (L"  image %u bytes, page %u\n", (UINTN)Actual, (UINTN)PageSize);
  Print (L"  reading image ...\n");
  Status = LoadImage ((CHAR16 *)Pname, &ImgBuf, Actual, PageSize);
  if (EFI_ERROR (Status)) { Print (L"  LoadImage: %r\n", Status);
                            return Status; }
  Print (L"  image read, calling BootLinux\n");
  Status = ObmBootStaged (ImgBuf, Actual);
  Print (L"  BootLinux returned: %r\n", Status);
  FreePool (ImgBuf);
  return Status;
}

/* Read-only active-slot pick. Deliberately NOT FindBootableSlot /
   GetActiveSlot: those call MarkPtnActive -> UpdatePartitionAttributes
   (GPT write) and HandleActiveSlotUnbootable. Picks the bootable slot
   with the active bit and the highest priority, touching nothing. */
STATIC EFI_STATUS
ObmPickBootPartition (CHAR16 *Pname, UINTN PnameCount)
{
  STATIC CHAR16 *Names[] = { L"boot_a", L"boot_b" };
  UINT64         BestPrio = 0;
  UINTN          i;
  INT32          Idx;
  UINT64         Attr, Prio;
  CHAR16        *Best = NULL;

  for (i = 0; i < ARRAY_SIZE (Names); i++) {
    Idx = GetPartitionIndex (Names[i]);
    if (Idx == INVALID_PTN) {
      Print (L"  %s: no partition entry\n", Names[i]);
      continue;
    }
    Attr = PtnEntries[Idx].PartEntry.Attributes;
    Prio = (Attr & PART_ATT_PRIORITY_VAL) >> PART_ATT_PRIORITY_BIT;
    Print (L"  %s attr=%lx active=%d prio=%d unbootable=%d\n", Names[i],
           Attr, (Attr & PART_ATT_ACTIVE_VAL) ? 1 : 0, (INTN)Prio,
           (Attr & PART_ATT_UNBOOTABLE_VAL) ? 1 : 0);
    if ((Attr & PART_ATT_ACTIVE_VAL) && !(Attr & PART_ATT_UNBOOTABLE_VAL) &&
        (Best == NULL || Prio > BestPrio)) {
      Best = Names[i];
      BestPrio = Prio;
    }
  }
  if (Best == NULL) return EFI_NOT_FOUND;
  return StrCpyS (Pname, PnameCount, Best);
}

/* Default: let the stock ABL boot Android through its normal path by
   rebooting (no key held -> the dual-boot gate skips UEFI). Chain-loading
   the Android kernel from inside Mu UEFI hung on device (2026-11-24: stuck
   after "calling BootLinux"); kept behind source = direct for research. */
STATIC EFI_STATUS
ObmBootAndroid (CONST obm_entry_t *E)
{
  CHAR16     Pname[16];
  EFI_STATUS Status;

  if (AsciiStrnCmp (E->source, "direct", 6) != 0) {
    ObmAskToCloseLid ("Android");
    RebootDevice (NORMAL_MODE);
    return EFI_DEVICE_ERROR;      /* unreachable on success */
  }
  Status = ObmPickBootPartition (Pname, ARRAY_SIZE (Pname));
  if (EFI_ERROR (Status)) return Status;
  return ObmBootPartition (Pname);
}

/* Scan every page of mapped RAM (memory-map types 1,2,4,7) for an
   Android boot image header that parses and carries a Linux cmdline
   ("rdinit="). Diagnostic locator for the embedded image: where ABL puts
   our kernel section / the fastboot download buffer is not known yet. */
STATIC VOID *
ObmFindLinuxImage (UINT64 *TotalOut)
{
  UINTN                  MapSize = 0, Key, DescSize, Hits = 0;
  UINT32                 DescVer;
  EFI_MEMORY_DESCRIPTOR  *Map, *D;
  UINT8                  *End, *Found = NULL;
  UINT64                 Pg, N;
  obm_boot_img_t         Probe;
  CHAR8                  Cmd[16];

  if (gBS->GetMemoryMap (&MapSize, NULL, &Key, &DescSize, &DescVer) !=
      EFI_BUFFER_TOO_SMALL)
    return NULL;
  MapSize += 8 * DescSize;
  Map = AllocatePool (MapSize);
  if (!Map) return NULL;
  if (EFI_ERROR (gBS->GetMemoryMap (&MapSize, Map, &Key, &DescSize,
                                    &DescVer))) {
    FreePool (Map);
    return NULL;
  }
  for (D = Map, End = (UINT8 *)Map + MapSize; (UINT8 *)D < End;
       D = (EFI_MEMORY_DESCRIPTOR *)((UINT8 *)D + DescSize)) {
    if (D->Type != 1 && D->Type != 2 && D->Type != 4 && D->Type != 7)
      continue;
    for (N = 0; N < D->NumberOfPages; N++) {
      UINT8 *P;
      Pg = D->PhysicalStart + (N << 12);
      P  = (UINT8 *)(UINTN)Pg;
      if (CompareMem (P, "ANDROID!", 8) != 0) continue;
      Hits++;
      if (obm_bootimg_parse (P, 96 * 1024 * 1024, &Probe) != OBM_OK) {
        if (Hits <= 8)
          Print (L"  magic @ %lx (type %d): invalid\n", Pg, (INTN)D->Type);
        continue;
      }
      CopyMem (Cmd, Probe.cmdline, 12);
      Cmd[12] = '\0';
      if (Hits <= 8)
        Print (L"  magic @ %lx (type %d): v%u k=%u cmd=%a\n", Pg,
               (INTN)D->Type, (UINTN)Probe.header_version,
               (UINTN)Probe.kernel_size, Cmd);
      if (!Found && AsciiStrnCmp (Probe.cmdline, "rdinit=", 7) == 0) {
        Found = P;
        *TotalOut = Probe.total_size;
      }
    }
  }
  Print (L"  scan done: %u magic hits\n", Hits);
  FreePool (Map);
  return Found;
}

/* Read-only: load an Android boot image stored at a byte offset inside a GPT
   partition (e.g. after the hybrid image in boot_a). This is the untethered
   source; `mem:` only works while the fastboot download buffer exists. */
STATIC EFI_STATUS
ObmReadPartImage (CONST CHAR8 *Spec, VOID **Out, UINTN *OutLen)
{
  CHAR16                 Pname[40];
  CHAR8                  Name[40];
  CONST CHAR8            *At = Spec;
  UINT64                 Off, PartBytes, Lba;
  UINT32                 Bs, MaxHandles = 1;
  UINTN                  n, Pages;
  HandleInfo             HList[1];
  PartiSelectFilter      Flt;
  EFI_BLOCK_IO_PROTOCOL  *Bio;
  EFI_STATUS             Status;
  obm_boot_img_t         Img;
  VOID                   *Hdr, *Buf;

  while (*At && *At != '@') At++;
  n = (UINTN)(At - Spec);
  if (*At != '@' || n == 0 || n >= sizeof (Name)) return EFI_INVALID_PARAMETER;
  CopyMem (Name, Spec, n); Name[n] = '\0';
  if (AsciiStrCmp (Name, "boot") == 0) {      /* follow the active slot, read-only pick */
    if (EFI_ERROR (ObmPickBootPartition (Pname, ARRAY_SIZE (Pname)))) return EFI_NOT_FOUND;
  } else {
    AsciiStrToUnicodeStrS (Name, Pname, ARRAY_SIZE (Pname));
  }
  Off = AsciiStrHexToUint64 (At + 1);

  ZeroMem (&Flt, sizeof (Flt));
  Flt.PartitionLabel = Pname;
  Status = GetBlkIOHandles (BLK_IO_SEL_PARTITIONED_GPT | BLK_IO_SEL_MEDIA_TYPE_NON_REMOVABLE |
                            BLK_IO_SEL_MATCH_PARTITION_LABEL, &Flt, HList, &MaxHandles);
  if (EFI_ERROR (Status) || MaxHandles != 1) {
    Print (L"  part %s: not found (%r, %u)\n", Pname, Status, MaxHandles);
    return EFI_NOT_FOUND;
  }
  Bio = HList[0].BlkIo;
  Bs = Bio->Media->BlockSize;
  PartBytes = MultU64x32 (Bio->Media->LastBlock + 1, Bs);
  if (Bs == 0 || (Off % Bs) != 0 || Off + EFI_PAGE_SIZE > PartBytes) return EFI_INVALID_PARAMETER;
  Lba = DivU64x32 (Off, Bs);

  Hdr = AllocatePages (1);
  if (!Hdr) return EFI_OUT_OF_RESOURCES;
  Status = Bio->ReadBlocks (Bio, Bio->Media->MediaId, Lba, EFI_PAGE_SIZE, Hdr);
  /* header-only parse: the length bound is the rest of the partition */
  if (EFI_ERROR (Status) ||
      obm_bootimg_parse (Hdr, (UINTN)(PartBytes - Off), &Img) != OBM_OK) {
    Print (L"  part %s@%lx: no valid boot image (%r)\n", Pname, Off, Status);
    FreePages (Hdr, 1);
    return EFI_LOAD_ERROR;
  }
  FreePages (Hdr, 1);

  Pages = EFI_SIZE_TO_PAGES ((UINTN)Img.total_size);
  Buf = AllocatePages (Pages);
  if (!Buf) return EFI_OUT_OF_RESOURCES;
  Status = Bio->ReadBlocks (Bio, Bio->Media->MediaId, Lba, EFI_PAGES_TO_SIZE (Pages), Buf);
  if (EFI_ERROR (Status) ||
      obm_bootimg_parse (Buf, EFI_PAGES_TO_SIZE (Pages), &Img) != OBM_OK) {
    FreePages (Buf, Pages);
    return EFI_ERROR (Status) ? Status : EFI_LOAD_ERROR;
  }
  Print (L"  linux image from %s@%lx, %lu bytes\n", Pname, Off, Img.total_size);
  *Out = Buf; *OutLen = (UINTN)Img.total_size;
  return EFI_SUCCESS;
}

STATIC EFI_STATUS
ObmBootLinuxImg (CONST obm_entry_t *E)
{
  VOID       *Buf = NULL;
  UINTN      Len = 0;
  EFI_STATUS Status;
  CHAR16     Path[160];

  if (AsciiStrnCmp (E->source, "esp:", 4) == 0) {
    AsciiStrToUnicodeStrS (E->source + 4, Path, ARRAY_SIZE (Path));
    Status = ObmReadEspFile (Path, &Buf, &Len);
    if (EFI_ERROR (Status)) return Status;
    Status = ObmBootStaged (Buf, Len);
    FreePool (Buf);
    return Status;
  }
  if (AsciiStrnCmp (E->source, "part:", 5) == 0) {
    Status = ObmReadPartImage (E->source + 5, &Buf, &Len);
    if (EFI_ERROR (Status)) return Status;
    return ObmBootStaged (Buf, Len);     /* returns only on failure */
  }
  if (AsciiStrnCmp (E->source, "mem:", 4) == 0) {
    /* Embedded image: try the configured address first, then locate it
       by scanning RAM. source = mem:<hex-address>. */
    obm_boot_img_t Probe;
    UINT64         Total = 0;
    UINT8          *P = (UINT8 *)(UINTN)obm_strtoul (E->source + 4, NULL, 16);

    if (P && obm_bootimg_parse (P, 96 * 1024 * 1024, &Probe) == OBM_OK) {
      Total = Probe.total_size;
    } else {
      Print (L"  not at %a, scanning RAM ...\n", E->source + 4);
      P = ObmFindLinuxImage (&Total);
      if (!P) { Print (L"  no embedded Linux image found\n");
                return EFI_LOAD_ERROR; }
    }
    Print (L"  linux image @ %p, %u bytes\n", P, (UINTN)Total);
    Print (L"  handing off in 8 s ...\n");
    MicroSecondDelay (8000000);
    Status = ObmBootStaged (P, (UINTN)Total);
    Print (L"  BootLinux returned: %r\n", Status);
    return Status;
  }
  return EFI_UNSUPPORTED;
}

/* `source` may list alternatives separated by '|', tried in order (the installed
   layout first, then the fastboot-boot RAM copy). */
STATIC EFI_STATUS
ObmBootLinuxSources (CONST obm_entry_t *E)
{
  obm_entry_t  One;
  CONST CHAR8  *P = E->source, *Bar;
  UINTN        n;
  EFI_STATUS   Status = EFI_NOT_FOUND;

  while (*P) {
    for (Bar = P; *Bar && *Bar != '|'; Bar++) ;
    n = (UINTN)(Bar - P);
    if (n > 0 && n < sizeof (One.source)) {
      CopyMem (&One, E, sizeof (One));
      CopyMem (One.source, P, n); One.source[n] = '\0';
      Print (L"  trying %a\n", One.source);
      Status = ObmBootLinuxImg (&One);   /* returns only on failure */
    }
    P = *Bar ? Bar + 1 : Bar;
  }
  return Status;
}

/* With the inverted gate, ABL's Android/Recovery boot only reaches the stock kernel when the
   Duo is closed at kernel entry; otherwise the menu comes back. Tell the user, then reboot. */
STATIC VOID
ObmAskToCloseLid (CONST CHAR8 *What)
{
  CHAR8  Buf[MAX_MSG_SIZE];
  UINT32 Y, s;

  for (s = 5; s > 0; s--) {
    Y = 0;
    gST->ConOut->ClearScreen (gST->ConOut);
    AsciiSPrint (Buf, sizeof (Buf), "%a:", What);
    ObmLine (&Y, Buf, BIG_FACTOR, BGR_YELLOW, BGR_BLACK);
    ObmLine (&Y, "CLOSE the Duo now", BIG_FACTOR, BGR_WHITE, BGR_BLACK);
    AsciiSPrint (Buf, sizeof (Buf), "restarting in %u s", s);
    ObmLine (&Y, Buf, COMMON_FACTOR, BGR_SILVER, BGR_BLACK);
    if (!mObmBigText) Print (L"%a: CLOSE the Duo now - restarting in %u s\n", What, s);
    MicroSecondDelay (1000000);
  }
}

STATIC EFI_STATUS
ObmLaunch (CONST obm_entry_t *E)
{
  if (!E) return EFI_NOT_FOUND;
  switch (E->loader) {
  case OBM_LOADER_RESET:
    if (ObmResetReason (E->args) == RECOVERY_MODE) ObmAskToCloseLid ("Android Recovery");
    RebootDevice (ObmResetReason (E->args));
    return EFI_SUCCESS; /* unreachable on success */
  case OBM_LOADER_BOOTLINUX:
    if (!AsciiStrCmp (E->id, "android"))
      return ObmBootAndroid (E);
    return ObmBootLinuxSources (E);
  case OBM_LOADER_EFI:
    return EFI_UNSUPPORTED; /* experimental path, phase 8+ */
  default:
    return EFI_INVALID_PARAMETER;
  }
}

/* ------------------------------------------------------------------ */
/* Entry point                                                         */
/* ------------------------------------------------------------------ */

EFI_STATUS
EFIAPI
OduBootManagerEntry (IN EFI_HANDLE ImageHandle,
                     IN EFI_SYSTEM_TABLE *SystemTable)
{
  EFI_STATUS    Status;
  obm_menu_cfg_t Cfg;
  obm_menu_t     Menu;
  VOID          *Buf;
  UINTN          Len;
  UINT32         Scan;

  /* ---- init, mirroring LinuxLoaderEntry's prerequisites ---- */
  Status = DeviceInfoInit ();
  if (EFI_ERROR (Status)) {
    Print (L"DeviceInfoInit failed: %r\n", Status);
    return Status;
  }
  EnumeratePartitions ();
  /* Fills PtnEntries/PartitionCount (read-only). Without it every
     GetPartitionIndex() returns INVALID_PTN — device evidence 2026-11-24:
     "Android 12 failed: not found". LinuxLoader.c does the same. */
  UpdatePartitionEntries ();
  BoardInit ();

  /* ---- config ---- */
  Buf = NULL; Len = 0;
  if (!EFI_ERROR (ObmReadEspFile (OBM_CFG_PATH, &Buf, &Len)) &&
      obm_entries_parse (Buf, Len, &Cfg) == OBM_OK) {
    FreePool (Buf);
  } else {
    if (Buf) FreePool (Buf);
    Status = obm_entries_parse (DEFAULT_CFG, sizeof (DEFAULT_CFG) - 1,
                                &Cfg);
    ASSERT (!EFI_ERROR (Status));
  }

  Status = obm_menu_init (&Menu, &Cfg);
  if (EFI_ERROR (Status)) {
    Print (L"No bootable entries\n");
    return Status;
  }

  /* one-shot marker */
  Buf = NULL; Len = 0;
  if (!EFI_ERROR (ObmReadEspFile (OBM_ONESHOT_PATH, &Buf, &Len))) {
    CHAR8 Id[OBM_MAX_ID] = {0};
    UINTN n = Len < sizeof (Id) - 1 ? Len : sizeof (Id) - 1;
    CopyMem (Id, Buf, n);
    while (n > 0 && (Id[n - 1] == '\n' || Id[n - 1] == '\r' ||
                     Id[n - 1] == ' '))
      Id[--n] = '\0';
    obm_menu_set_oneshot (&Menu, Id);
    FreePool (Buf);
  }

#ifdef OBM_TEST_STOP_ON_FAIL
  /* test builds: prove the read-only partition loader on the device with the stock
     Android image at boot_<active>@0 (parsed only, never booted) */
  {
    VOID  *T = NULL;
    UINTN TLen = 0;
    EFI_STATUS Ts = ObmReadPartImage ("boot@0", &T, &TLen);
    Print (L"selftest part:boot@0 -> %r (%u bytes)\n", Ts, TLen);
    if (!EFI_ERROR (Ts)) FreePages (T, EFI_SIZE_TO_PAGES (TLen));
    MicroSecondDelay (1500000);
  }
#endif
  /* ---- main loop: key poll + countdown ---- */
  ObmDraw (&Menu);
  while (Menu.state == OBM_MENU_BROWSING) {
    Scan = SCAN_NULL;
    GetKeyPress (&Scan);
    if (Scan != SCAN_NULL) {
      obm_menu_key (&Menu, ObmMapKey (Scan));
      ObmDrainKeys ();
      MicroSecondDelay (250000); /* debounce held volume keys */
      ObmDraw (&Menu);
    }
    MicroSecondDelay (OBM_KEY_POLL_MS * 1000);
    obm_menu_tick (&Menu, OBM_KEY_POLL_MS);
    if (Menu.state == OBM_MENU_BROWSING &&
        (Menu.remain_ms % 1000) < OBM_KEY_POLL_MS)
      ObmDraw (&Menu); /* refresh countdown ~1/s */
  }

  /* ---- launch + fallback: keep attempts on screen (no clear) ---- */
  gST->ConOut->ClearScreen (gST->ConOut);
  while (Menu.state == OBM_MENU_LAUNCH && Menu.chosen) {
    Print (L"Booting %a ...\n", Menu.chosen->label);
    Status = ObmLaunch (Menu.chosen);
    Print (L"  %a failed: %r\n", Menu.chosen->label, Status);
#ifdef OBM_TEST_STOP_ON_FAIL
    Print (L"  [test build] stopped; press Power to continue the fallback chain\n");
    do { Scan = SCAN_NULL; GetKeyPress (&Scan); MicroSecondDelay (50000); } while (Scan != SCAN_SUSPEND);
#endif
    MicroSecondDelay (20000000); /* let the user read it */
    if (!obm_menu_fail (&Menu)) break;
  }

  if (Menu.state == OBM_MENU_EXHAUSTED) {
    Print (L"All boot entries failed; press Power for fastboot\n");
    MicroSecondDelay (8000000);
    RebootDevice (FASTBOOT_MODE);
  }
  return EFI_SUCCESS;
}
