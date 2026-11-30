/*
 * Menu state machine (host-testable core of the UEFI app).
 *
 * Deterministic: caller feeds key events and elapsed milliseconds;
 * the machine decides when an entry must be launched. Fallback is
 * driven by the loader reporting failure.
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */
#ifndef OBM_MENU_H
#define OBM_MENU_H

#include "entries.h"

typedef enum {
  OBM_KEY_NONE = 0,
  OBM_KEY_UP,        /* volume up   (SCAN_UP)      */
  OBM_KEY_DOWN,      /* volume down (SCAN_DOWN)    */
  OBM_KEY_CONFIRM,   /* power/enter (SCAN_SUSPEND) */
  OBM_KEY_BACK,      /* cancel/reserved            */
} obm_key_t;

typedef enum {
  OBM_MENU_BROWSING = 0,  /* waiting for keys/timeout */
  OBM_MENU_LAUNCH,        /* entry chosen - caller should boot it */
  OBM_MENU_EXHAUSTED,     /* every fallback failed   */
} obm_menu_state_t;

typedef struct {
  const obm_menu_cfg_t *cfg;
  size_t        index;        /* current cursor (entries[] order) */
  uint32_t      remain_ms;    /* countdown for auto-select        */
  obm_menu_state_t state;
  const obm_entry_t *chosen;  /* valid when state == LAUNCH       */
  char          oneshot[OBM_MAX_ID]; /* boot-once target, "" = none */
  bool          oneshot_done;
  uint32_t      failed_mask;  /* bit i: entries[i] already failed */
} obm_menu_t;

/* Init over parsed cfg; cursor starts on default (or first enabled). */
obm_status_t obm_menu_init(obm_menu_t *m, const obm_menu_cfg_t *cfg);

/* Feed one key. Resets the auto-select countdown (user is present). */
void obm_menu_key(obm_menu_t *m, obm_key_t key);

/* Advance time; timeout selects default. */
void obm_menu_tick(obm_menu_t *m, uint32_t elapsed_ms);

/*
 * Set the boot-once entry (e.g. from an ESP marker). Consumed on the
 * first launch decision: after it runs (success or fail), subsequent
 * boots must not re-select it.
 */
obm_status_t obm_menu_set_oneshot(obm_menu_t *m, const char *id);

/*
 * Report that `m->chosen` failed to load. Follows its `fallback` id,
 * else the menu default; OBM_MENU_EXHAUSTED when nothing is left.
 * The returned entry becomes the new `chosen` (state LAUNCH).
 */
const obm_entry_t *obm_menu_fail(obm_menu_t *m);

#endif /* OBM_MENU_H */
