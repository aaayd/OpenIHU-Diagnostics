/* sessions.c - what is kept: one folder for each session, data\sessions\<date and time>[_sim].
 *
 *   session.json    name, times, vehicle, state
 *   notes.json      the technician's notes, each with its time
 *   scan-NN.json    a scan (scan.c)
 *   rec-NN.csv/json a recording (record.c); event-NN.csv/json what the black box kept
 *
 * Simulated sessions carry it in their name and in every file, and are never mixed with the others. Files are written
 * whole or not at all; a recording grows line by line, so what was read before a power cut is there. */
#include "diag/diag.h"
#include "platform/platform.h"

static struct { char id[40], name[80], vin[18]; u32 started, ended; double odo; int sim, open; } g_ses;

const char *ses_now(void) { return g_ses.id; }

void ses_path(char *out, u32 cap, const char *id, const char *file)
{
  st_fmt(out, cap, "%s\\sessions%s%s%s%s", g_data, id[0] ? "\\" : "", id, file && file[0] ? "\\" : "", file ? file : "");
}

/* names that go into a path: letters, digits, - _ and, for files, one dot */
static int plain(const char *s, int dots)
{
  u32 i;
  for (i = 0; s[i]; i++) {
    char c = st_lower(s[i]);
    if (c == '.' && dots-- > 0 && i) continue;
    if (!(c >= 'a' && c <= 'z') && !st_isdigit(c) && c != '-' && c != '_') return 0;
  }
  return i > 0 && i < 40;
}

int ses_file_valid(const char *f) { return plain(f, 1); }

int ses_valid(const char *id)
{
  char p[400];
  if (!plain(id, 0)) return 0;
  ses_path(p, sizeof p, id, "session.json");
  return pl_exists(p);
}

static int save(void)
{
  char p[400], t[40];
  st_buf b;
  int rc;
  sb_init(&b);
  sb_fmt(&b, "{\"schema\":%u,\"type\":\"session\",\"id\":\"%s\",\"name\":", SCHEMA, g_ses.id); sb_json(&b, g_ses.name);
  st_time(t, sizeof t, g_ses.started, 0);
  sb_fmt(&b, ",\"simulated\":%s,\"started\":\"%s\",\"startedUnix\":%u", g_ses.sim ? "true" : "false", t, g_ses.started);
  if (g_ses.ended) { st_time(t, sizeof t, g_ses.ended, 0); sb_fmt(&b, ",\"ended\":\"%s\",\"endedUnix\":%u", t, g_ses.ended); }
  sb_fmt(&b, ",\"state\":\"%s\",\"vin\":", g_ses.open ? "open" : "closed"); sb_json(&b, g_ses.vin);
  sb_str(&b, ",\"odoKm\":"); if (g_ses.odo >= 0) sb_real(&b, g_ses.odo, 1); else sb_str(&b, "null");
  sb_str(&b, ",\"app\":\"" APP_NAME " " ST_VERSION "\"}");
  ses_path(p, sizeof p, g_ses.id, "session.json");
  rc = b.failed ? -1 : pl_write_all(p, b.p, b.len);
  sb_free(&b);
  return rc;
}

int ses_open(void)
{
  char p[400], t[40];
  u32 i;
  pl_lock();
  if (g_ses.open) { pl_unlock(); return 0; }
  memset(&g_ses, 0, sizeof g_ses);
  g_ses.started = pl_unix();
  g_ses.sim = vehicle_simulated();
  g_ses.odo = -1;
  st_time(t, sizeof t, g_ses.started, 2);
  for (i = 0; i < 100; i++) {                          /* two in a second, or a clock that was put back */
    if (i) st_fmt(g_ses.id, sizeof g_ses.id, "%s-%u%s", t, i + 1, g_ses.sim ? "_sim" : ""); else st_fmt(g_ses.id, sizeof g_ses.id, "%s%s", t, g_ses.sim ? "_sim" : "");
    ses_path(p, sizeof p, g_ses.id, 0);
    if (!pl_exists(p)) break;
  }
  g_ses.open = 1;
  st_time(t, sizeof t, g_ses.started, 1);
  st_fmt(g_ses.name, sizeof g_ses.name, "%s%s", g_ses.sim ? "Simulated " : "Session ", t);
  i = (u32)(pl_mkdirs(p) || save());
  if (i) pl_log("sessions: %s could not be made", p);
  pl_unlock();
  return (int)i;
}

void ses_vehicle(void)
{
  pl_lock();
  if (g_ses.open) { st_copy(g_ses.vin, sizeof g_ses.vin, V.vin); if (V.odo >= 0) g_ses.odo = V.odo; save(); }
  pl_unlock();
}

static void count_one(void *ctx, const char *name, int isdir) { (void)isdir; if (!st_eq(name, "session.json")) (*(u32 *)ctx)++; }

void ses_close(void)
{
  char p[400];
  u32 n = 0;
  pl_lock();
  if (g_ses.open) {
    g_ses.open = 0; g_ses.ended = pl_unix();
    ses_path(p, sizeof p, g_ses.id, 0);
    pl_list(p, count_one, &n);
    if (!n) pl_rmtree(p); else save();                 /* connected and nothing kept: no empty folder */
    g_ses.id[0] = 0;
  }
  pl_unlock();
}

/* ---- the others ------------------------------------------------------------------------------------- */

typedef struct { char (*id)[40]; u32 n; } names;

static void name_one(void *ctx, const char *name, int isdir)
{
  names *l = ctx;
  u32 i;
  if (!isdir || !plain(name, 0) || l->n >= 400) return;
  for (i = l->n++; i; i--) {                           /* the newest first: the names begin with the date */
    const char *a = l->id[i - 1], *b = name;
    while (*a && *a == *b) { a++; b++; }
    if ((u8)*a >= (u8)*b) break;
    memcpy(l->id[i], l->id[i - 1], 40);
  }
  st_copy(l->id[i], 40, name);
}

static u32 all(names *l)
{
  char p[400];
  l->n = 0;
  l->id = pl_alloc(400 * 40);
  if (!l->id) return 0;
  ses_path(p, sizeof p, "", 0);
  pl_list(p, name_one, l);
  return l->n;
}

typedef struct { u32 scans, recs, events; double kb; const char *dir; u32 top_scan, top_rec, top_event; } tally;

static void tally_one(void *ctx, const char *name, int isdir)
{
  tally *t = ctx;
  char p[500];
  pl_file f;
  u32 n = 0, *count = 0, *top = 0, len = st_len(name);
  const char *d = 0;
  if (isdir) return;
  st_fmt(p, sizeof p, "%s\\%s", t->dir, name);
  f = pl_open(p, 0);
  if (f) { t->kb += pl_size(f) / 1024.0; pl_close(f); }
  if (len < 5 || !st_eq(name + len - 5, ".json")) return;
  if (st_starts(name, "scan-")) { count = &t->scans; top = &t->top_scan; d = name + 5; }
  else if (st_starts(name, "rec-")) { count = &t->recs; top = &t->top_rec; d = name + 4; }
  else if (st_starts(name, "event-")) { count = &t->events; top = &t->top_event; d = name + 6; }
  if (!d) return;
  for (; st_isdigit(*d); d++) n = n * 10 + (u32)(*d - '0');
  (*count)++;
  if (n > *top) *top = n;
}

static void tally_up(tally *t, const char *id, char path[400])
{
  memset(t, 0, sizeof *t);
  ses_path(path, 400, id, 0);
  t->dir = path;
  pl_list(path, tally_one, t);
}

u32 ses_next(const char *id, const char *kind)
{
  tally t;
  char p[400];
  tally_up(&t, id, p);
  return (kind[0] == 's' ? t.top_scan : kind[0] == 'r' ? t.top_rec : t.top_event) + 1;
}

double ses_used_mb(void)
{
  names l;
  tally t;
  char p[400];
  double kb = 0;
  u32 i, n = all(&l);
  for (i = 0; i < n; i++) { tally_up(&t, l.id[i], p); kb += t.kb; }
  pl_free(l.id);
  return kb / 1024;
}

/* what session.json says; for one that a power cut or a bad disk has damaged, what is known without it */
static void put_info(st_buf *b, const char *id, const char *text, u32 n)
{
  if (text && js_sound(text, n)) { sb_str(b, text); return; }
  sb_str(b, "{\"id\":"); sb_json(b, id); sb_fmt(b, ",\"name\":\"Damaged session\",\"started\":\"\",\"vin\":\"\",\"damaged\":true,\"simulated\":%s}", st_find(id, "_sim") ? "true" : "false");
}

void ses_list_json(st_buf *b)
{
  names l;
  u32 i, n = all(&l), size, wrote = 0;
  double kb = 0;
  sb_str(b, "{\"sessions\":[");
  for (i = 0; i < n; i++) {
    tally t;
    char p[400], file[440], *text;
    tally_up(&t, l.id[i], p);
    kb += t.kb;
    st_fmt(file, sizeof file, "%s\\session.json", p);
    text = pl_read_all(file, &size, 8192);
    sb_fmt(b, "%s{\"scans\":%u,\"recordings\":%u,\"events\":%u,\"current\":%s,\"kb\":", wrote++ ? "," : "", t.scans, t.recs, t.events, st_eq(l.id[i], g_ses.id) ? "true" : "false");
    sb_real(b, t.kb, 0);
    sb_str(b, ",\"info\":"); put_info(b, l.id[i], text, size); sb_str(b, "}");
    pl_free(text);
  }
  sb_str(b, "],\"usedMb\":"); sb_real(b, kb / 1024, 1);
  sb_fmt(b, ",\"maxMb\":%u}", S.max_mb);
  pl_free(l.id);
}

typedef struct { st_buf *b; const char *dir; u32 n; char (*name)[40]; } files;

static void file_one(void *ctx, const char *name, int isdir)
{
  files *f = ctx;
  u32 i, len = st_len(name);
  if (isdir || f->n >= 200 || !plain(name, 1) || len < 6 || !st_eq(name + len - 5, ".json")) return;
  if (!st_starts(name, "scan-") && !st_starts(name, "rec-") && !st_starts(name, "event-")) return;
  for (i = f->n++; i; i--) {
    const char *a = f->name[i - 1], *b = name;
    while (*a && *a == *b) { a++; b++; }
    if ((u8)*a <= (u8)*b) break;
    memcpy(f->name[i], f->name[i - 1], 40);
  }
  st_copy(f->name[i], 40, name);
}

/* a session with a line for each thing in it; the things themselves are read one by one */
void ses_json(st_buf *b, const char *id)
{
  char p[400], *text;
  files f;
  u32 i, n;
  ses_path(p, sizeof p, id, "session.json");
  text = pl_read_all(p, &n, 8192);
  sb_str(b, "{\"info\":"); put_info(b, id, text, n);
  pl_free(text);
  ses_path(p, sizeof p, id, "notes.json");
  text = pl_read_all(p, &n, 262144);
  sb_str(b, ",\"notes\":"); sb_str(b, text && js_sound(text, n) ? text : "[]");
  pl_free(text);
  sb_fmt(b, ",\"current\":%s,\"items\":[", st_eq(id, g_ses.id) ? "true" : "false");
  memset(&f, 0, sizeof f);
  f.name = pl_alloc(200 * 40);
  ses_path(p, sizeof p, id, 0);
  if (f.name) pl_list(p, file_one, &f);
  for (i = 0; i < f.n; i++) {
    js_arena a;
    js_node *o;
    char file[40];
    st_copy(file, sizeof file, f.name[i]);
    file[st_len(file) - 5] = 0;
    ses_path(p, sizeof p, id, f.name[i]);
    text = pl_read_all(p, &n, 4u << 20);
    o = text ? js_parse(text, n, &a) : 0;
    sb_str(b, i ? ",{\"file\":" : "{\"file\":"); sb_json(b, file);
    if (o) {
      sb_str(b, ",\"type\":"); sb_json(b, js_str(o, "type", ""));
      sb_str(b, ",\"kind\":"); sb_json(b, js_str(o, "kind", ""));
      sb_str(b, ",\"text\":"); sb_json(b, js_str(o, "text", ""));
      sb_str(b, ",\"outcome\":"); sb_json(b, js_str(o, "outcome", ""));
      sb_fmt(b, ",\"faults\":%u,\"asked\":%u,\"seconds\":%u,\"startedUnix\":%u", js_num(o, "faults", 0), js_num(o, "asked", 0), js_num(o, "seconds", 0), js_num(o, "startedUnix", 0));
      js_free(&a);
    } else sb_str(b, ",\"type\":\"damaged\"");
    sb_str(b, "}");
    pl_free(text);
  }
  sb_str(b, "]}");
  pl_free(f.name);
}

/* ---- changes the user makes ----------------------------------------------------------------------------- */

/* sets a field of a session.json that is not the open one, by writing it again from what is in it */
static const char *rewrite(const char *id, const char *name, const char *state)
{
  char p[400], *text;
  js_arena a;
  js_node *o, *k;
  st_buf b;
  u32 n = 0, w = 0;
  const char *e = 0;
  ses_path(p, sizeof p, id, "session.json");
  text = pl_read_all(p, &n, 8192);
  o = text ? js_parse(text, n, &a) : 0;
  if (!o) { pl_free(text); return "That session cannot be read."; }
  sb_init(&b);
  sb_str(&b, "{");
  for (k = o->child; k; k = k->next) {
    if (k->type == JS_ARR || k->type == JS_OBJ) continue;
    sb_str(&b, w++ ? "," : ""); sb_json(&b, k->key); sb_str(&b, ":");
    if (st_eq(k->key, "name") && name) sb_json(&b, name);
    else if (st_eq(k->key, "state") && state) sb_json(&b, state);
    else if (k->type == JS_STR) sb_json(&b, k->str);
    else if (k->type == JS_NUM) { const char *c = k->str; while (st_isdigit(*c) || *c == '.' || *c == '-') sb_add(&b, c++, 1); }
    else sb_str(&b, k->type == JS_NULL ? "null" : k->num ? "true" : "false");
  }
  sb_str(&b, "}");
  if (b.failed || pl_write_all(p, b.p, b.len)) e = "It could not be saved.";
  sb_free(&b);
  js_free(&a);
  pl_free(text);
  return e;
}

const char *ses_rename(const char *id, const char *name)
{
  const char *e = 0;
  if (!name[0]) return "A name is needed.";
  pl_lock();
  if (st_eq(id, g_ses.id)) { st_copy(g_ses.name, sizeof g_ses.name, name); if (save()) e = "It could not be saved."; }
  else e = rewrite(id, name, 0);
  pl_unlock();
  return e;
}

const char *ses_note(const char *id, const char *text)
{
  char p[400], *old, t[40];
  u32 n = 0;
  st_buf b;
  const char *e = 0;
  if (!text[0]) return "The note is empty.";
  pl_lock();
  ses_path(p, sizeof p, id, "notes.json");
  old = pl_read_all(p, &n, 262144);
  if (!old && pl_exists(p)) { pl_unlock(); return "There is no more room for notes in this session."; }
  sb_init(&b);
  while (n && old[n - 1] != ']') n--;
  if (old && n > 2) { sb_add(&b, old, n - 1); sb_str(&b, ","); } else sb_str(&b, "[");
  st_time(t, sizeof t, pl_unix(), 0);
  sb_fmt(&b, "{\"time\":\"%s\",\"text\":", t); sb_json(&b, text); sb_str(&b, "}]");
  if (b.failed || pl_write_all(p, b.p, b.len)) e = "The note could not be saved.";
  sb_free(&b);
  pl_free(old);
  pl_unlock();
  return e;
}

const char *ses_delete(const char *id, const char *file)
{
  char p[400], name[60];
  const char *e = 0;
  pl_lock();
  if (st_eq(id, g_ses.id) && (!file || st_starts(file, "rec-"))) e = "This session is open. Disconnect first.";
  else if (!file) { ses_path(p, sizeof p, id, 0); if (pl_rmtree(p)) e = "It could not be deleted completely."; }
  else {
    st_fmt(name, sizeof name, "%s.csv", file); ses_path(p, sizeof p, id, name); pl_delete(p);
    st_fmt(name, sizeof name, "%s.json", file); ses_path(p, sizeof p, id, name); if (pl_delete(p)) e = "It could not be deleted.";
  }
  pl_unlock();
  return e;
}

/* a recording that nobody ended: its last line may be half a line, the rest is good (rec_read_json skips it) */
typedef struct { u32 ms, n; } reach;
static void reach_one(void *ctx, u32 ms, int sig, int has, double v, const char *text) { reach *r = ctx; (void)sig; (void)has; (void)v; (void)text; r->ms = ms; r->n++; }

static void recover(const char *id)
{
  files f;
  char p[400], *text;
  u32 i, n;
  memset(&f, 0, sizeof f);
  f.name = pl_alloc(200 * 40);
  if (!f.name) return;
  ses_path(p, sizeof p, id, 0);
  pl_list(p, file_one, &f);
  for (i = 0; i < f.n; i++) {
    const char *at, *from;
    if (!st_starts(f.name[i], "rec-")) continue;
    ses_path(p, sizeof p, id, f.name[i]);
    text = pl_read_all(p, &n, 65536);
    if (text && (at = st_find(text, "\"outcome\":\"running\"")) != 0 && (from = st_find(text, "\"seconds\":")) != 0 && from < at) {
      st_buf b;
      reach r = { 0, 0 };
      char file[40];
      st_copy(file, sizeof file, f.name[i]);
      file[st_len(file) - 5] = 0;
      rec_each(id, file, reach_one, &r);               /* how far it got is in the readings, not in the description */
      sb_init(&b);
      sb_add(&b, text, (u32)(from - text)); sb_fmt(&b, "\"seconds\":%u,\"lines\":%u,\"outcome\":\"recovered\"", r.ms / 1000u, r.n); sb_str(&b, at + 19);
      if (!b.failed) pl_write_all(p, b.p, b.len);
      sb_free(&b);
    }
    pl_free(text);
  }
  pl_free(f.name);
}

void ses_init(void)
{
  names l;
  u32 i, n, now = pl_unix(), size;
  char p[400];
  ses_path(p, sizeof p, "", 0);
  pl_mkdirs(p);
  n = all(&l);
  for (i = 0; i < n; i++) {
    char *text, *at;
    js_arena a;
    js_node *o;
    u32 started = 0;
    int open;
    ses_path(p, sizeof p, l.id[i], "session.json");
    text = pl_read_all(p, &size, 8192);
    if (!text) continue;
    at = (char *)st_find(text, "\"state\":\"open\"");
    open = at != 0;
    o = js_parse(text, size, &a);
    if (o) { started = js_num(o, "startedUnix", 0); js_free(&a); }
    pl_free(text);
    if (open) { pl_log("sessions: %s was not closed; what was saved is kept", l.id[i]); recover(l.id[i]); rewrite(l.id[i], 0, "recovered"); }
    else if (S.keep_days && started && now > started && (now - started) / 86400u > S.keep_days) {      /* only if the user has set a limit */
      ses_path(p, sizeof p, l.id[i], 0);
      pl_log("sessions: %s is older than %u days and is deleted, as set", l.id[i], S.keep_days);
      pl_rmtree(p);
    }
  }
  pl_free(l.id);
}
