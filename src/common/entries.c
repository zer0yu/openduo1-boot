/*
 * Entry schema parser - see entries.h.
 * SPDX-License-Identifier: BSD-2-Clause
 */
#include "entries.h"

const char *obm_loader_name(obm_loader_t l)
{
  switch (l) {
  case OBM_LOADER_BOOTLINUX: return "bootlinux";
  case OBM_LOADER_EFI:       return "efi";
  case OBM_LOADER_RESET:     return "reset";
  default:                   return "?";
  }
}

obm_status_t obm_loader_from_name(const char *s, obm_loader_t *out)
{
  if (!s || !out) return OBM_ERR_PARAM;
  if (!strcmp(s, "bootlinux")) *out = OBM_LOADER_BOOTLINUX;
  else if (!strcmp(s, "efi"))  *out = OBM_LOADER_EFI;
  else if (!strcmp(s, "reset")) *out = OBM_LOADER_RESET;
  else return OBM_ERR_PARSE;
  return OBM_OK;
}

static char *trim(char *s)
{
  char *e;
  while (*s == ' ' || *s == '\t' || *s == '\r') s++;
  e = s + strlen(s);
  while (e > s && (e[-1] == ' ' || e[-1] == '\t' || e[-1] == '\r'))
    *--e = '\0';
  return s;
}

static void set_str(char *dst, size_t cap, const char *src)
{
  size_t n = strlen(src);
  if (n >= cap) n = cap - 1;
  memcpy(dst, src, n);
  dst[n] = '\0';
}

static obm_status_t apply_kv(obm_menu_cfg_t *cfg, obm_entry_t *cur,
                             const char *key, const char *val)
{
  if (!cur) { /* [menu] scope */
    if (!strcmp(key, "default")) { set_str(cfg->default_id,
        sizeof(cfg->default_id), val); return OBM_OK; }
    if (!strcmp(key, "timeout")) { cfg->timeout_s =
        (uint32_t)strtoul(val, NULL, 10); return OBM_OK; }
    return OBM_ERR_PARSE;
  }
  if (!strcmp(key, "id"))       set_str(cur->id, sizeof(cur->id), val);
  else if (!strcmp(key, "label")) set_str(cur->label,
        sizeof(cur->label), val);
  else if (!strcmp(key, "enabled"))
    cur->enabled = !strcmp(val, "true") || !strcmp(val, "1") ||
                   !strcmp(val, "yes");
  else if (!strcmp(key, "loader"))
    return obm_loader_from_name(val, &cur->loader);
  else if (!strcmp(key, "source")) set_str(cur->source,
        sizeof(cur->source), val);
  else if (!strcmp(key, "args"))   set_str(cur->args,
        sizeof(cur->args), val);
  else if (!strcmp(key, "fallback")) set_str(cur->fallback,
        sizeof(cur->fallback), val);
  else if (!strcmp(key, "timeout"))
    cur->timeout_s = (uint32_t)strtoul(val, NULL, 10);
  else
    return OBM_ERR_PARSE;
  return OBM_OK;
}

obm_status_t obm_entries_parse(const char *buf, size_t len,
                               obm_menu_cfg_t *cfg)
{
  obm_entry_t *cur = NULL;
  size_t pos = 0;
  int in_menu = 0;

  if (!buf || !cfg || len == 0) return OBM_ERR_PARAM;
  memset(cfg, 0, sizeof(*cfg));
  cfg->timeout_s = 8; /* default menu timeout */
  set_str(cfg->default_id, sizeof(cfg->default_id), "android");

  while (pos < len) {
    size_t eol = pos;
    char line[512];
    char *s, *eq;
    while (eol < len && buf[eol] != '\n') eol++;
    size_t llen = eol - pos;
    if (llen >= sizeof(line)) return OBM_ERR_PARSE;
    memcpy(line, buf + pos, llen); line[llen] = '\0';
    pos = eol + 1;

    s = trim(line);
    if (!*s || *s == '#' || *s == ';') continue;
    /* strip trailing comment */
    for (char *p = s; *p; p++)
      if (*p == ';' || *p == '#') { *p = '\0'; break; }
    s = trim(s);
    if (!*s) continue;

    if (!strcmp(s, "[menu]")) { in_menu = 1; cur = NULL; continue; }
    if (!strcmp(s, "[entry]")) {
      in_menu = 0;
      if (cfg->count >= OBM_MAX_ENTRIES) return OBM_ERR_OVERFLOW;
      cur = &cfg->entries[cfg->count++];
      memset(cur, 0, sizeof(*cur));
      cur->enabled = true;
      continue;
    }
    if (*s == '[') return OBM_ERR_PARSE;

    eq = strchr(s, '=');
    if (!eq) return OBM_ERR_PARSE;
    *eq = '\0';
    obm_status_t st = apply_kv(cfg, in_menu ? NULL : cur,
                               trim(s), trim(eq + 1));
    if (st != OBM_OK) return st;
  }

  if (cfg->count == 0) return OBM_ERR_EMPTY;
  for (size_t i = 0; i < cfg->count; i++) {
    if (!cfg->entries[i].id[0]) return OBM_ERR_PARSE; /* id required */
  }
  return OBM_OK;
}

const obm_entry_t *obm_entries_find(const obm_menu_cfg_t *cfg,
                                    const char *id)
{
  if (!cfg || !id) return NULL;
  for (size_t i = 0; i < cfg->count; i++)
    if (!strcmp(cfg->entries[i].id, id)) return &cfg->entries[i];
  return NULL;
}

const obm_entry_t *obm_entries_default(const obm_menu_cfg_t *cfg)
{
  const obm_entry_t *e = obm_entries_find(cfg, cfg->default_id);
  if (e && e->enabled) return e;
  /* fall back to first enabled entry, then NULL */
  for (size_t i = 0; i < cfg->count; i++)
    if (cfg->entries[i].enabled) return &cfg->entries[i];
  return NULL;
}
