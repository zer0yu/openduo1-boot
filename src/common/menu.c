/*
 * Menu state machine - see menu.h.
 * SPDX-License-Identifier: BSD-2-Clause
 */
#include "menu.h"

static size_t first_enabled(const obm_menu_cfg_t *cfg)
{
  for (size_t i = 0; i < cfg->count; i++)
    if (cfg->entries[i].enabled) return i;
  return cfg->count; /* == "none" */
}

static size_t index_of(const obm_menu_cfg_t *cfg, const char *id)
{
  for (size_t i = 0; i < cfg->count; i++)
    if (!strcmp(cfg->entries[i].id, id)) return i;
  return cfg->count;
}

obm_status_t obm_menu_init(obm_menu_t *m, const obm_menu_cfg_t *cfg)
{
  size_t i;
  if (!m || !cfg || cfg->count == 0) return OBM_ERR_PARAM;
  memset(m, 0, sizeof(*m));
  m->cfg = cfg;
  m->remain_ms = cfg->timeout_s * 1000u;
  i = index_of(cfg, cfg->default_id);
  if (i >= cfg->count || !cfg->entries[i].enabled)
    i = first_enabled(cfg);
  m->index = i;
  if (i >= cfg->count) { m->state = OBM_MENU_EXHAUSTED; return OBM_ERR_EMPTY; }
  return OBM_OK;
}

static void move(obm_menu_t *m, int dir)
{
  const obm_menu_cfg_t *c = m->cfg;
  size_t i = m->index, n = c->count;
  for (size_t step = 0; step < n; step++) {
    i = (dir > 0) ? (i + 1) % n : (i + n - 1) % n;
    if (c->entries[i].enabled) { m->index = i; return; }
  }
}

void obm_menu_key(obm_menu_t *m, obm_key_t key)
{
  if (!m || m->state != OBM_MENU_BROWSING) return;
  switch (key) {
  case OBM_KEY_UP:
    move(m, -1); break;
  case OBM_KEY_DOWN:
    move(m, +1); break;
  case OBM_KEY_CONFIRM:
    m->chosen = &m->cfg->entries[m->index];
    m->state  = OBM_MENU_LAUNCH;
    return;
  default:
    return; /* NONE/BACK: keep browsing */
  }
  /* any nav key resets the countdown */
  m->remain_ms = m->cfg->timeout_s * 1000u;
}

void obm_menu_tick(obm_menu_t *m, uint32_t elapsed_ms)
{
  const obm_entry_t *e;
  if (!m || m->state != OBM_MENU_BROWSING) return;

  /* one-shot pre-empts everything, exactly once */
  if (m->oneshot[0] && !m->oneshot_done) {
    e = obm_entries_find(m->cfg, m->oneshot);
    m->oneshot_done = true;
    if (e && e->enabled) {
      m->chosen = e;
      m->state  = OBM_MENU_LAUNCH;
      return;
    }
    m->oneshot[0] = '\0'; /* stale marker: ignore */
  }

  if (m->cfg->timeout_s == 0) return; /* wait forever */
  if (elapsed_ms >= m->remain_ms) {
    e = obm_entries_default(m->cfg);
    if (!e) { m->state = OBM_MENU_EXHAUSTED; return; }
    m->chosen = e;
    m->state  = OBM_MENU_LAUNCH;
  } else {
    m->remain_ms -= elapsed_ms;
  }
}

obm_status_t obm_menu_set_oneshot(obm_menu_t *m, const char *id)
{
  if (!m || !id || strlen(id) >= OBM_MAX_ID) return OBM_ERR_PARAM;
  strcpy(m->oneshot, id);
  m->oneshot_done = false;
  return OBM_OK;
}

const obm_entry_t *obm_menu_fail(obm_menu_t *m)
{
  const obm_entry_t *next = NULL;
  char fb[OBM_MAX_ID];
  size_t failed_idx, i;

  if (!m || m->state != OBM_MENU_LAUNCH || !m->chosen) return NULL;

  /* mark the entry that just failed; each entry tries at most once */
  for (i = 0; i < m->cfg->count; i++)
    if (&m->cfg->entries[i] == m->chosen) break;
  failed_idx = i;
  if (failed_idx < 32) m->failed_mask |= 1u << failed_idx;

  fb[0] = '\0';
  if (m->chosen->fallback[0])
    strcpy(fb, m->chosen->fallback);

  /* candidates in order: entry fallback, then menu default */
  const char *cand[2] = { fb, m->cfg->default_id };
  for (int c = 0; c < 2 && !next; c++) {
    if (!cand[c][0]) continue;
    i = index_of(m->cfg, cand[c]);
    if (i >= m->cfg->count) continue;
    if (!m->cfg->entries[i].enabled) continue;
    if (i < 32 && (m->failed_mask & (1u << i))) continue;
    next = &m->cfg->entries[i];
  }
  /* last resort: any enabled entry not yet tried */
  if (!next)
    for (i = 0; i < m->cfg->count; i++)
      if (m->cfg->entries[i].enabled &&
          !(i < 32 && (m->failed_mask & (1u << i)))) {
        next = &m->cfg->entries[i];
        break;
      }

  if (!next) {
    m->state  = OBM_MENU_EXHAUSTED;
    m->chosen = NULL;
    return NULL;
  }
  m->chosen = next; /* stays in LAUNCH: caller boots `next` */
  return next;
}
