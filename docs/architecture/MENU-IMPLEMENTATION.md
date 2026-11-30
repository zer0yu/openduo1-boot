# Menu Implementation Interface

Phase 5 design doc for `src/boot-manager/OpenDuo1BootManager.c` and
`src/common/`. Status tags per `LOADER-CONTRACTS.md`.

## Components

| File | Role |
|---|---|
| `src/common/bootimg.c` | Android boot image v0–v2 parser/validator (mirrors BootImage.h) |
| `src/common/entries.c` | `entries.cfg` INI parser → `obm_menu_cfg_t` |
| `src/common/loadplan.c` | BootLinux placement policy → load addresses |
| `src/common/menu.c` | Menu FSM: nav, timeout, one-shot, fallback mask |
| `src/common/obm_libc.h` | host-libc ⇄ EDK2 BaseLib facade (`EDKII_BUILD`) |
| `src/boot-manager/OpenDuo1BootManager.c` | UEFI app shell: ESP I/O, key loop, draw, dispatch |

## UEFI app flow

```
DeviceInfoInit → EnumeratePartitions → BoardInit        (BootLib)
→ read \EFI\openduo1\entries.cfg (first SFS volume) → obm_entries_parse
   fallback: compiled-in DEFAULT_CFG
→ read \EFI\openduo1\oneshot (optional) → obm_menu_set_oneshot
→ loop 50 ms: GetKeyPress → obm_menu_key; obm_menu_tick(+50 ms);
   redraw on change / ~1 s countdown refresh
→ LAUNCH → ObmLaunch(entry):
      reset      → RebootDevice(NORMAL/RECOVERY/FASTBOOT from args)
      bootlinux  → android: LoadImageAndAuth+BootLinux
                   openduo1: esp:<path> file → bootimg validate →
                   (Phase 7: stage + BootLinux)
      efi        → unsupported (Phase 8+ experiment)
→ failure → obm_menu_fail → next entry → …→ OBM_MENU_EXHAUSTED
   → RebootDevice(FASTBOOT_MODE) as last resort
```

## Input contract

| Physical | SCAN_ code | obm_key_t | Effect |
|---|---|---|---|
| Volume Up | `SCAN_UP` | `OBM_KEY_UP` | cursor up (wraps), resets countdown |
| Volume Down | `SCAN_DOWN` | `OBM_KEY_DOWN` | cursor down (wraps), resets countdown |
| Power | `SCAN_SUSPEND` | `OBM_KEY_CONFIRM` | launch selected entry |

Provided by `QcomButtonDxe` → SimpleTextInputEx → `GetKeyPress()`
(BootLib KeyPad). **[V]** in source; key→scan binding confirmed on
device in Phase 6.

## Rendering

MVP: `Print()`/ConOut text (proven by `gST->ConOut` use in
MenuKeysDetection). Later: DrawUI-based screen
(`DrawMenu`/`UpdateMsgBackground`) matching Qualcomm menu look — needs
a DISPLAY_MENU_TYPE slot or custom drawing loop.

## Config resolution order

1. `\EFI\openduo1\entries.cfg` on the first FAT volume exposing it.
2. `DEFAULT_CFG` compiled in — Android default, all four entries.

The one-shot file contains one entry id (e.g. `openduo1`) and is
honored once per boot; the manager deletes/overwrites it only under an
approved write policy (Phase 9 design). Stale/unknown ids are ignored.
