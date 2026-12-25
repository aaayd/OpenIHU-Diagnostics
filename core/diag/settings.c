/* settings.c - the settings, in data\settings.json. */
#include "diag/diag.h"
#include "platform/platform.h"

settings S;
char g_data[260], g_app[260];

enum { T_TEXT, T_NUM, T_REAL };
static const struct { const char *key; u8 type; void *at; u32 cap; const char *allowed; u32 lo, hi; const char *dflt; } F[] = {
  { "theme", T_TEXT, S.theme, sizeof S.theme, "auto,light,dark", 0, 0, "dark" },
  { "temp", T_TEXT, S.temp, sizeof S.temp, "C,F", 0, 0, "C" },
  { "pressure", T_TEXT, S.pressure, sizeof S.pressure, "bar,kPa,psi", 0, 0, "bar" },
  { "distance", T_TEXT, S.distance, sizeof S.distance, "km,mi", 0, 0, "km" },
  { "textScale", T_NUM, &S.text_scale, 0, 0, 90, 130, "100" },
  { "ip", T_TEXT, S.ip, sizeof S.ip, 0, 0, 0, "192.168.0.10" },
  { "port", T_NUM, &S.port, 0, 0, 0, 65535, "35000" },
  { "way", T_NUM, &S.link, 0, 0, 1, 2, "2" },
  { "worked", T_NUM, &S.worked, 0, 0, 0, 1, "0" },
  { "rate", T_NUM, &S.rate, 0, 0, 0, 2, "1" },
  { "modulesMoving", T_NUM, &S.modules_moving, 0, 0, 0, 1, "0" },
  { "idleMinutes", T_NUM, &S.idle_min, 0, 0, 1, 30, "5" },
  { "boxBefore", T_NUM, &S.box_before, 0, 0, 15, 180, "60" },
  { "boxAfter", T_NUM, &S.box_after, 0, 0, 5, 120, "30" },
  { "boxVolts", T_REAL, &S.box_volts, 0, 0, 0, 15, "11.5" },
  { "maxMb", T_NUM, &S.max_mb, 0, 0, 20, 2000, "200" },
  { "keepDays", T_NUM, &S.keep_days, 0, 0, 0, 3650, "0" },
  { "favourites", T_TEXT, S.favourites, sizeof S.favourites, 0, 0, 0, "volts,coolant,oil_temp,rpm,regen_due,boost_is" },
  { "accepted", T_NUM, &S.accepted, 0, 0, 0, 1, "0" },
};
#define N (sizeof F / sizeof *F)

static int in_list(const char *list, const char *v)
{
  u32 n = st_len(v);
  for (; *list; list++) {
    if (st_starts(list, v) && (list[n] == ',' || !list[n])) return 1;
    while (*list && *list != ',') list++;
    if (!*list) break;
  }
  return 0;
}

static int put(u32 i, const char *v)
{
  u32 n;
  double d;
  if (F[i].type == T_TEXT) {
    if (st_len(v) >= F[i].cap || (F[i].allowed && !in_list(F[i].allowed, v))) return -1;
    st_copy(F[i].at, F[i].cap, v);
  } else if (F[i].type == T_NUM) {
    if (!st_parse_u32(v, &n) || n < F[i].lo || n > F[i].hi) return -1;
    *(u32 *)F[i].at = n;
  } else {
    d = st_atof(v);
    if (d < F[i].lo || d > F[i].hi) return -1;
    *(double *)F[i].at = d;
  }
  return 0;
}

void settings_json(st_buf *b)
{
  u32 i;
  sb_str(b, "{");
  for (i = 0; i < N; i++) {
    sb_fmt(b, "%s\"%s\":", i ? "," : "", F[i].key);
    if (F[i].type == T_TEXT) sb_json(b, F[i].at);
    else if (F[i].type == T_NUM) sb_fmt(b, "%u", *(u32 *)F[i].at);
    else sb_real(b, *(double *)F[i].at, 1);
  }
  sb_str(b, "}");
}

void settings_load(void)
{
  char path[300], *text, v[40];
  u32 i, n = 0;
  js_arena a;
  js_node *o, *k;
  for (i = 0; i < N; i++) put(i, F[i].dflt);
  st_fmt(path, sizeof path, "%s\\settings.json", g_data);
  text = pl_read_all(path, &n, 16384);
  o = text ? js_parse(text, n, &a) : 0;
  if (o) {
    for (i = 0; i < N; i++) {                          /* what is damaged or out of range keeps its default */
      u32 c = 0;
      if (!(k = js_get(o, F[i].key))) continue;
      if (k->type == JS_STR) { put(i, k->str); continue; }
      if (k->type != JS_NUM) continue;
      while (c < sizeof v - 1 && (st_isdigit(k->str[c]) || k->str[c] == '.')) { v[c] = k->str[c]; c++; }
      v[c] = 0;
      put(i, v);
    }
    js_free(&a);
  }
  pl_free(text);
}

const char *settings_set(const char *key, const char *value)
{
  char path[300];
  st_buf b;
  u32 i;
  const char *e = 0;
  for (i = 0; i < N && !st_eq(F[i].key, key); i++) {}
  if (i == N) return "There is no such setting.";
  pl_lock();
  if (put(i, value)) { pl_unlock(); return "That value is not possible."; }
  sb_init(&b);
  settings_json(&b);
  st_fmt(path, sizeof path, "%s\\settings.json", g_data);
  if (b.failed || pl_write_all(path, b.p, b.len)) e = "The setting could not be saved.";
  sb_free(&b);
  pl_unlock();
  return e;
}
