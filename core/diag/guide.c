/* guide.c - the general advice for fault codes, content\guide.json. It is this project's own wording about what a code
 * of the standard means in general. It is not from Volvo and says so on every screen and in every report. */
#include "diag/diag.h"
#include "platform/platform.h"

static js_node *g_guide;

void guide_load(const char *path)
{
  static js_arena a;
  u32 n = 0;
  char *text = pl_read_all(path, &n, 1u << 20);       /* kept for good */
  g_guide = text ? js_parse(text, n, &a) : 0;
  if (!g_guide) pl_log("guide: %s cannot be read", path);
}

const char *guide_version(void) { return g_guide ? js_str(g_guide, "version", "") : ""; }

static int names(js_node *list, const char *code)
{
  js_node *k;
  for (k = list ? list->child : 0; k; k = k->next) if (k->type == JS_STR && st_eq(k->str, code)) return 1;
  return 0;
}

/* the entry for a code, else for its family; 0: a code of the maker or nothing written */
js_node *guide_find(const char *code)
{
  js_node *k, *best = 0;
  u32 most = 0;
  if (!g_guide || !dtc_standard(code)) return 0;
  if ((k = js_get(g_guide, "entries")) != 0) for (k = k->child; k; k = k->next) if (names(js_get(k, "codes"), code)) return k;
  if ((k = js_get(g_guide, "families")) != 0) for (k = k->child; k; k = k->next) {
    const char *p = js_str(k, "prefix", "");
    if (p[0] && st_starts(code, p) && st_len(p) > most) { best = k; most = st_len(p); }
  }
  return best;
}

static void put_list(st_buf *b, js_node *e, const char *key)
{
  js_node *k = js_get(e, key);
  u32 n = 0;
  sb_fmt(b, ",\"%s\":[", key);
  for (k = k ? k->child : 0; k; k = k->next) if (k->type == JS_STR) { if (n++) sb_str(b, ","); sb_json(b, k->str); }
  sb_str(b, "]");
}

void guide_json(st_buf *b, const char *code)
{
  js_node *e = guide_find(code);
  char t[200];
  const char *title = dtc_title(code, t, sizeof t);
  sb_str(b, "{\"code\":"); sb_json(b, code);
  sb_fmt(b, ",\"standard\":%s,\"title\":", dtc_standard(code) ? "true" : "false"); sb_json(b, title ? title : "");
  sb_str(b, ",\"titlesFrom\":"); sb_json(b, dtc_dataset());
  sb_str(b, ",\"version\":"); sb_json(b, guide_version());
  sb_fmt(b, ",\"found\":%s,\"exact\":%s", e ? "true" : "false", e && js_get(e, "codes") ? "true" : "false");
  if (e) {
    sb_str(b, ",\"means\":"); sb_json(b, js_str(e, "means", ""));
    put_list(b, e, "related"); put_list(b, e, "causes"); put_list(b, e, "checks"); put_list(b, e, "live");
  }
  sb_str(b, "}");
}
