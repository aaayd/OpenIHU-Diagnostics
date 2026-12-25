/* export.c - an export, from a session to a USB stick.
 *
 * 1. Everything is made in a folder on the unit (data\export) and can be looked at there.
 * 2. It is copied to the stick into a folder that is called ".partial" until it is complete.
 * 3. Each file is read back from the stick and its SHA-256 compared. Only then the folder gets its name, and only then
 *    the screen says that it worked.
 * Whatever goes wrong, the session on the unit stays as it is, and what was made can be written again. Nothing on a stick
 * is ever opened, run or read, apart from the files this has just written. */
#include "report/report.h"
#include "diag/diag.h"
#include "platform/platform.h"

enum { X_IDLE, X_MAKING, X_READY, X_WRITING, X_DONE, X_FAILED };
typedef struct { char name[60]; u32 size; char hash[65]; } made;
static struct {
  int phase, stop, write_after;
  char step[80], error[260], name[60], stick[12], target[120];
  u32 done, total, kb;
  export_what w;
  made file[24];
  u32 files;
  char vin[18];
} X;

static void local(char *out, u32 cap, const char *file) { st_fmt(out, cap, "%s\\export%s%s", g_data, file[0] ? "\\" : "", file); }

static void step(const char *what) { pl_lock(); st_copy(X.step, sizeof X.step, what); pl_unlock(); }

static int fail(const char *why) { pl_lock(); st_copy(X.error, sizeof X.error, why); pl_unlock(); pl_log("export: %s", why); return -1; }

/* ---- making the files ------------------------------------------------------------------------------------ */

/* the VIN can also be in a name, a note or a log: wherever it is, it goes when it is to be left out */
static void scrub(char *p, u32 n)
{
  static const char OUT[] = "[VIN--- removed]";       /* and a space: as long as a VIN, so that nothing moves */
  u32 i, k;
  if (!X.w.hide_vin || !X.vin[0]) return;
  for (i = 0; i + 17 <= n; i++) {
    for (k = 0; k < 17 && st_lower(p[i + k]) == st_lower(X.vin[k]); k++) {}
    if (k == 17) { for (k = 0; k < 17; k++) p[i + k] = k < 16 ? OUT[k] : ' '; }
  }
}

static int add_file(const char *name)
{
  made *m;
  char p[400];
  local(p, sizeof p, name);
  if (X.files >= sizeof X.file / sizeof *X.file) return -1;
  m = &X.file[X.files];
  st_copy(m->name, sizeof m->name, name);
  if (sha256_file(p, m->hash, &m->size, 0)) return fail("A file could not be read back on the unit.");
  X.files++;
  return 0;
}

static int save(const char *name, st_buf *b)
{
  char p[400];
  int rc = 0;
  if (b->failed) rc = fail("The unit has not enough memory for this export. Leave out recordings, or export them one at a time.");
  else {
    if (b->len) scrub(b->p, b->len);
    local(p, sizeof p, name);
    if (pl_write_all(p, b->p ? b->p : "", b->len)) rc = fail("The unit's own storage is full or cannot be written.");
    else rc = add_file(name);
  }
  sb_free(b);
  return rc;
}

/* writes a tree again, without what is to be left out */
static void put_json(st_buf *b, js_node *n, const report_src *s, js_node *parent)
{
  js_node *k;
  u32 i = 0;
  if (!n) { sb_str(b, "null"); return; }
  if (n->key && st_eq(n->key, "vin") && s->w->hide_vin) { sb_str(b, "null"); return; }
  if (n->key && st_eq(n->key, "odoKm") && s->w->hide_odo) { sb_str(b, "null"); return; }
  if (n->key && st_eq(n->key, "value") && parent && js_get(parent, "identifying")) { sb_json(b, ident_shown(s, parent)); return; }
  if (s->w->hide_odo && n->type == JS_OBJ && (st_starts(js_str(n, "id", ""), "odo"))) { sb_str(b, "{\"id\":\"odo\",\"removed\":true}"); return; }
  switch (n->type) {
  case JS_NULL: sb_str(b, "null"); break;
  case JS_BOOL: sb_str(b, n->num ? "true" : "false"); break;
  case JS_STR: sb_json(b, n->str); break;
  case JS_NUM: { const char *c = n->str; while (st_isdigit(*c) || *c == '-' || *c == '.' || *c == 'e' || *c == 'E' || *c == '+') sb_add(b, c++, 1); break; }
  case JS_ARR: case JS_OBJ:
    sb_str(b, n->type == JS_ARR ? "[" : "{");
    for (k = n->child; k; k = k->next) {
      if (i++) sb_str(b, ",");
      if (n->type == JS_OBJ) { sb_json(b, k->key); sb_str(b, ":"); }
      put_json(b, k, s, n);
    }
    sb_str(b, n->type == JS_ARR ? "]" : "}");
  }
}

static void csv(st_buf *b, const char *v, int last)
{
  sb_str(b, "\"");
  for (; *v; v++) { if (*v == '"') sb_str(b, "\"\""); else if ((u8)*v >= 32) sb_add(b, v, 1); }
  sb_str(b, last ? "\"\r\n" : "\",");
}

static js_node *mods(const report_src *s) { js_node *m = js_get(s->scan, "modules"); return m ? m->child : 0; }

static int make_dtcs(const report_src *s)
{
  st_buf b;
  js_node *m, *c, *k;
  char st[160];
  sb_init(&b);
  sb_str(&b, "\xEF\xBB\xBFmodule,module_address,code,failure_type,code_as_sent,title,title_source,failure_type_meaning,status,status_byte,read_at_utc,odometer_km,simulated\r\n");
  for (m = mods(s); m; m = m->next) for (c = js_get(m, "dtcs"), c = c ? c->child : 0; c; c = c->next) {
    char odo[24] = "";
    csv(&b, js_str(m, "code", ""), 0); csv(&b, js_str(m, "address", ""), 0); csv(&b, js_str(c, "code", ""), 0); csv(&b, js_str(c, "ftb", ""), 0); csv(&b, js_str(c, "raw", ""), 0);
    csv(&b, js_str(c, "title", ""), 0); csv(&b, js_str(c, "title", "")[0] ? js_str(s->scan, "titles", "") : js_bool(c, "standard", 0) ? "not in the list" : "defined by the maker", 0);
    csv(&b, js_str(c, "ftbText", ""), 0);
    st[0] = 0;
    for (k = js_get(c, "status"), k = k ? k->child : 0; k; k = k->next) { if (st[0]) st_cat(st, sizeof st, " "); st_cat(st, sizeof st, k->str ? k->str : ""); }
    csv(&b, st, 0); csv(&b, js_str(c, "statusByte", ""), 0); csv(&b, js_str(s->scan, "started", ""), 0);
    if ((k = js_get(s->scan, "odoKm")) != 0 && k->type == JS_NUM && !s->w->hide_odo) st_fmt(odo, sizeof odo, "%u", (u32)st_atof(k->str));
    csv(&b, odo, 0); csv(&b, js_bool(s->scan, "simulated", 0) ? "yes" : "no", 1);
  }
  return save("dtcs.csv", &b);
}

static int make_inventory(const report_src *s)
{
  st_buf b;
  js_node *m;
  static const char *const KEEP[] = { "code", "name", "address", "state", "stateText", "rttMs", "ident", "read" };
  u32 n = 0, i, w;
  sb_init(&b);
  sb_fmt(&b, "{\"schema\":%u,\"type\":\"ecu-inventory\",\"simulated\":%s,\"scannedAt\":", SCHEMA, js_bool(s->scan, "simulated", 0) ? "true" : "false"); sb_json(&b, js_str(s->scan, "started", ""));
  sb_str(&b, ",\"modules\":[");
  for (m = mods(s); m; m = m->next) {
    sb_str(&b, n++ ? ",{" : "{");
    for (i = w = 0; i < sizeof KEEP / sizeof *KEEP; i++) { js_node *k = js_get(m, KEEP[i]); if (!k) continue; if (w++) sb_str(&b, ","); sb_json(&b, KEEP[i]); sb_str(&b, ":"); put_json(&b, k, s, m); }
    sb_str(&b, "}");
  }
  sb_str(&b, "]}");
  return save("ecu-inventory.json", &b);
}

static int make_freeze(const report_src *s)
{
  st_buf b;
  js_node *m, *c;
  u32 n = 0;
  sb_init(&b);
  sb_fmt(&b, "{\"schema\":%u,\"type\":\"freeze-frames\",\"simulated\":%s,\"note\":\"freeze: decoded values. extra: bytes in the maker's own layout, not decoded.\",\"codes\":[", SCHEMA, js_bool(s->scan, "simulated", 0) ? "true" : "false");
  for (m = mods(s); m; m = m->next) for (c = js_get(m, "dtcs"), c = c ? c->child : 0; c; c = c->next) {
    js_node *f = js_get(c, "freeze"), *x = js_get(c, "extra");
    if (!f && !x) continue;
    sb_str(&b, n++ ? ",{\"module\":" : "{\"module\":"); sb_json(&b, js_str(m, "code", ""));
    sb_str(&b, ",\"code\":"); sb_json(&b, js_str(c, "code", "")); sb_str(&b, ",\"raw\":"); sb_json(&b, js_str(c, "raw", ""));
    if (f) { sb_str(&b, ",\"freeze\":"); put_json(&b, f, s, c); }
    if (x) { sb_str(&b, ",\"extra\":"); put_json(&b, x, s, c); }
    sb_str(&b, "}");
  }
  sb_str(&b, "]}");
  return save("freeze-frames.json", &b);
}

/* session.json: the session with its scan, the scan before, the notes and a list of what else there is */
static int make_session(const report_src *s)
{
  st_buf b;
  sb_init(&b);
  sb_fmt(&b, "{\"schema\":%u,\"type\":\"export\",\"app\":\"" APP_NAME " " ST_VERSION "\",\"made\":", SCHEMA); sb_json(&b, s->created);
  sb_str(&b, ",\"times\":\"UTC, by the head unit's clock\",\"units\":\"metric; each value carries its unit\",\"session\":"); put_json(&b, s->info, s, 0);
  sb_str(&b, ",\"scan\":"); put_json(&b, s->scan, s, 0);
  sb_str(&b, ",\"scanBefore\":"); put_json(&b, s->before, s, 0);
  sb_str(&b, ",\"items\":"); put_json(&b, s->items, s, 0);
  sb_str(&b, ",\"notes\":"); if (s->w->notes) put_json(&b, s->notes, s, 0); else sb_str(&b, "[]");
  sb_str(&b, "}");
  return save("session.json", &b);
}

typedef struct { st_buf b; pl_file f; int bad; const char *file; u32 unix0, lines; int sim, hide_odo; } live;

static void live_flush(live *l)
{
  if (l->b.failed || (l->b.len && pl_write(l->f, l->b.p, l->b.len))) l->bad = 1;
  l->b.len = 0;
}

static void live_line(void *ctx, u32 ms, int sig, int has, double v, const char *text)
{
  live *l = ctx;
  char t[40];
  if (l->bad || X.stop) return;
  if (sig >= 0 && l->hide_odo && st_starts(SIG[sig].id, "odo")) return;
  csv(&l->b, l->file, 0);
  sb_real(&l->b, ms / 1000.0, 3); sb_str(&l->b, ",");
  st_time(t, sizeof t, l->unix0 + ms / 1000u, 0); csv(&l->b, t, 0);
  if (sig < 0) { u32 at = l->b.len; sb_str(&l->b, "\"marker\","); csv(&l->b, text, 0); if (!l->b.failed) scrub(l->b.p + at, l->b.len - at); sb_str(&l->b, "\"\",\"\",\"\",\"\","); }
  else {
    csv(&l->b, SIG[sig].id, 0); csv(&l->b, SIG[sig].name, 0);
    if (has) sb_real(&l->b, v, SIG[sig].dec > 2 ? SIG[sig].dec : 2);
    sb_str(&l->b, ","); csv(&l->b, SIG[sig].unit, 0);
    if (SIG[sig].pid) st_fmt(t, sizeof t, "SAE J1979 %02X", (u32)SIG[sig].pid); else if (SIG[sig].did) st_fmt(t, sizeof t, "Volvo %04X (OBDb)", (u32)SIG[sig].did); else st_copy(t, sizeof t, SIG[sig].plus >= 0 ? "worked out" : "adapter or head unit");
    csv(&l->b, t, 0); csv(&l->b, has ? "ok" : "no valid value", 0);
  }
  csv(&l->b, l->sim ? "yes" : "no", 1);
  l->lines++;
  if (l->b.len > 30000) live_flush(l);
}

static int make_live(const report_src *s)
{
  live l;
  char p[400];
  js_node *k;
  static const char HEAD[] = "\xEF\xBB\xBFrecording,seconds,time_utc,signal,name,value,unit,source,quality,simulated\r\n";
  memset(&l, 0, sizeof l);
  sb_init(&l.b);
  local(p, sizeof p, "live-data.csv");
  l.f = pl_open(p, 1);
  if (!l.f) return fail("The unit's own storage is full or cannot be written.");
  l.sim = js_bool(s->info, "simulated", 0); l.hide_odo = s->w->hide_odo;
  sb_str(&l.b, HEAD);
  for (k = s->items ? s->items->child : 0; k && !X.stop; k = k->next) {
    const char *type = js_str(k, "type", "");
    if (!(st_eq(type, "recording") && s->w->recordings) && !(st_eq(type, "event") && s->w->events)) continue;
    l.file = js_str(k, "file", ""); l.unix0 = js_num(k, "startedUnix", 0);
    rec_each(s->w->session, l.file, live_line, &l);
  }
  live_flush(&l);
  if (pl_flush(l.f)) l.bad = 1;
  pl_close(l.f);
  sb_free(&l.b);
  if (l.bad) return fail("The unit's own storage is full or cannot be written.");
  if (!l.lines) { pl_delete(p); return 0; }
  return add_file("live-data.csv");
}

static int make_notes(const report_src *s)
{
  st_buf b;
  js_node *k;
  u32 n = 0;
  sb_init(&b);
  for (k = s->notes ? s->notes->child : 0; k; k = k->next, n++) { sb_str(&b, js_str(k, "time", "")); sb_str(&b, "\r\n"); sb_str(&b, js_str(k, "text", "")); sb_str(&b, "\r\n\r\n"); }
  if (!n) { sb_free(&b); return 0; }
  return save("notes.txt", &b);
}

static int make_log(const char *name)
{
  char p[400], to[80];
  st_buf b;
  char *text;
  u32 n = 0;
  st_fmt(p, sizeof p, "%s\\%s", g_data, name);
  text = pl_read_all(p, &n, 2u << 20);
  if (!text) return 0;
  sb_init(&b);
  sb_add(&b, text, n);
  pl_free(text);
  st_fmt(to, sizeof to, "ihu-logs\\%s", name);
  return save(to, &b);
}

static int make_report(const char *name, void (*kind)(doc *), const report_src *s)
{
  doc d;
  if (X.stop) return -1;
  kind(&d);
  report_write(&d, s);
  return save(name, &d.b);
}

static int make_manifest(const report_src *s)
{
  st_buf b;
  u32 i;
  char name[60];
  sb_init(&b);
  sb_fmt(&b, "{\"schema\":%u,\"type\":\"manifest\",\"app\":\"" APP_NAME " " ST_VERSION "\",\"session\":", SCHEMA); sb_json(&b, s->w->session);
  sb_str(&b, ",\"made\":"); sb_json(&b, s->created);
  sb_fmt(&b, ",\"simulated\":%s,\"complete\":true,\"removed\":[", js_bool(s->info, "simulated", 0) ? "true" : "false");
  i = 0;
  if (s->w->hide_vin) { sb_str(&b, "\"vin\""); i++; }
  if (s->w->hide_serial) sb_str(&b, i++ ? ",\"serial numbers\"" : "\"serial numbers\"");
  if (s->w->hide_odo) sb_str(&b, i++ ? ",\"odometer\"" : "\"odometer\"");
  if (!s->w->notes) sb_str(&b, i++ ? ",\"notes\"" : "\"notes\"");
  sb_str(&b, "],\"hash\":\"SHA-256\",\"files\":[");
  for (i = 0; i < X.files; i++) {
    u32 k;
    for (k = 0; X.file[i].name[k]; k++) name[k] = X.file[i].name[k] == '\\' ? '/' : X.file[i].name[k];
    name[k] = 0;
    sb_str(&b, i ? ",{\"name\":" : "{\"name\":"); sb_json(&b, name); sb_fmt(&b, ",\"bytes\":%u,\"sha256\":\"%s\"}", X.file[i].size, X.file[i].hash);
  }
  sb_str(&b, "]}");
  return save("manifest.json", &b);
}

static js_node *load(const char *session, const char *file, char **text, js_arena *a)
{
  char p[400], f[40];
  u32 n = 0;
  if (!file[0]) return 0;
  st_fmt(f, sizeof f, "%s.json", file);
  ses_path(p, sizeof p, session, f);
  *text = pl_read_all(p, &n, 8u << 20);
  return *text ? js_parse(*text, n, a) : 0;
}

static int make_all(void)
{
  char p[400], created[40], *t1 = 0, *t2 = 0;
  st_buf ses, unit;
  js_arena a1, a2, a3, a4;
  js_node *root = 0, *scan = 0, *before = 0, *ihu = 0;
  report_src s;
  export_what *w = &X.w;
  int rc = -1;
  u32 i;
  memset(&s, 0, sizeof s);
  X.files = 0; X.kb = 0; X.done = 0;
  X.total = 3u + (u32)w->html + (u32)w->pdf + (u32)w->txt + 2u * (u32)w->csv + 2u * (u32)w->json + (u32)w->zip + (u32)w->logs;
  local(p, sizeof p, "");
  pl_rmtree(p);
  st_time(created, sizeof created, pl_unix(), 0);
  sb_init(&ses); sb_init(&unit);
  local(p, sizeof p, "ihu-logs");
  if (pl_mkdirs(p)) { fail("The unit's own storage cannot be written."); goto out; }
  step("Reading the session");
  ses_json(&ses, w->session);
  root = ses.p && !ses.failed ? js_parse(ses.p, ses.len, &a1) : 0;
  s.info = js_get(root, "info");
  if (!root || !s.info || s.info->type != JS_OBJ) { fail("The session cannot be read."); goto out; }
  s.notes = js_get(root, "notes"); s.items = js_get(root, "items"); s.w = w; s.created = created;
  scan = load(w->session, w->scan, &t1, &a2); before = load(w->before_session, w->before_scan, &t2, &a3);
  if (w->scan[0] && !scan) { fail("The scan cannot be read."); goto out; }
  s.scan = scan; s.before = before;
  st_copy(X.vin, sizeof X.vin, js_str(s.info, "vin", ""));
  if (!X.vin[0]) st_copy(X.vin, sizeof X.vin, js_str(scan, "vin", ""));
  if (w->ihu) { ihu_json(&unit); ihu = unit.p && !unit.failed ? js_parse(unit.p, unit.len, &a4) : 0; s.ihu = ihu; }
#define DO(what, call) do { if (X.stop) goto out; step(what); if (call) goto out; X.done++; } while (0)
  if (w->html) DO("Report as HTML", make_report("report.html", html_doc, &s));
  if (w->pdf) DO("Report as PDF", make_report("report.pdf", pdf_doc, &s));
  if (w->txt) DO("Report as text", make_report("report.txt", text_doc, &s));
  if (w->json) { DO("Session", make_session(&s)); if (scan) DO("Modules and freeze frames", make_inventory(&s) || make_freeze(&s)); }
  if (w->csv) { if (scan) DO("Fault codes", make_dtcs(&s)); DO("Recordings", make_live(&s)); }
  if (w->notes) DO("Notes", make_notes(&s));
  if (w->ihu && ihu) { st_buf b; sb_init(&b); put_json(&b, ihu, &s, 0); DO("Head unit", save("ihu-logs\\head-unit.json", &b)); }
  if (w->logs) DO("Logs", make_log("diag.log") || make_log("view.log"));
  DO("List of contents", make_manifest(&s));
  if (w->zip) {
    zip_out z;
    char from[400], inside[60];
    int bad;
    step("ZIP file");
    local(p, sizeof p, "OpenIHU-Diagnostics.zip");
    zip_begin(&z, p);
    for (i = 0; i < X.files; i++) {
      u32 k;
      for (k = 0; X.file[i].name[k]; k++) inside[k] = X.file[i].name[k] == '\\' ? '/' : X.file[i].name[k];
      inside[k] = 0;
      local(from, sizeof from, X.file[i].name);
      zip_add(&z, inside, from);
    }
    bad = zip_finish(&z);
    if (bad) { fail("The ZIP file could not be made."); goto out; }
    if (add_file("OpenIHU-Diagnostics.zip")) goto out;
    X.done++;
  }
  for (i = 0; i < X.files; i++) X.kb += (X.file[i].size + 1023u) / 1024u;
  rc = 0;
out:
  if (ihu) js_free(&a4);
  if (before) js_free(&a3);
  if (scan) js_free(&a2);
  if (root) js_free(&a1);
  pl_free(t1); pl_free(t2);
  sb_free(&ses); sb_free(&unit);
  return rc;
}

/* ---- to the stick --------------------------------------------------------------------------------------------- */

static const char *trouble(void)
{
  char p[40];
  double free_mb = 0, total = 0;
  if (X.stop) return "Stopped. Nothing was left on the stick, and the session is still on the unit.";
  if (!stick_valid(X.stick)) return "The stick was taken out before everything was written. The session is still on the unit: plug it in again and write once more.";
  st_fmt(p, sizeof p, "\\%s", X.stick);
  if (!pl_space(p, &free_mb, &total) && free_mb < 1) return "The stick is full. The session is still on the unit.";
  return "The stick could not be written. It may be write-protected or damaged. The session is still on the unit.";
}

static int copy_file(const char *from, const char *to)
{
  static u8 buf[32768];
  pl_file a = pl_open(from, 0), b = a ? pl_open(to, 1) : 0;
  int r = -1, bad = !a || !b;
  while (!bad && !X.stop && (r = pl_read(a, buf, sizeof buf)) > 0) if (pl_write(b, buf, (u32)r)) bad = 1;
  if (r < 0 || X.stop) bad = 1;
  if (b && pl_flush(b)) bad = 1;
  if (a) pl_close(a);
  if (b) pl_close(b);
  return bad ? -1 : 0;
}

static int write_all(void)
{
  char base[120], part[160], final[160], from[400], to[260], hash[65];
  double free_mb = 0, total_mb = 0;
  u32 i, size;
  X.done = 0; X.total = X.files * 2;
  step("Checking the stick");
  if (!stick_valid(X.stick)) return fail("There is no such USB stick. Plug it in and choose it again.");
  st_fmt(base, sizeof base, "\\%s", X.stick);
  if (pl_space(base, &free_mb, &total_mb) || total_mb <= 0) return fail("The stick cannot be read. It has to be formatted as FAT32.");
  if (free_mb * 1024 < X.kb + 512.0) return fail("There is not enough room on the stick for this export.");
  st_cat(base, sizeof base, "\\OpenIHU-Diagnostics");
  if (pl_mkdirs(base)) return fail(trouble());
  for (i = 1; i < 100; i++) {                          /* an earlier export of this session stays */
    if (i == 1) st_fmt(final, sizeof final, "%s\\%s_session", base, X.w.session); else st_fmt(final, sizeof final, "%s\\%s_session-%u", base, X.w.session, i);
    if (!pl_exists(final)) break;
  }
  st_fmt(part, sizeof part, "%s.partial", final);
  pl_rmtree(part);
  st_fmt(to, sizeof to, "%s\\ihu-logs", part);
  if (pl_mkdirs(part)) return fail(trouble());
  for (i = 0; i < X.files; i++) if (st_starts(X.file[i].name, "ihu-logs")) { if (pl_mkdirs(to)) goto bad; break; }
  for (i = 0; i < X.files; i++) {
    step(X.file[i].name);
    local(from, sizeof from, X.file[i].name);
    st_fmt(to, sizeof to, "%s\\%s", part, X.file[i].name);
    if (copy_file(from, to)) goto bad;
    X.done++;
  }
  for (i = 0; i < X.files; i++) {
    char t[80];
    st_fmt(t, sizeof t, "Checking %s", X.file[i].name); step(t);
    st_fmt(to, sizeof to, "%s\\%s", part, X.file[i].name);
    if (X.stop || sha256_file(to, hash, &size, 0)) goto bad;
    if (size != X.file[i].size || !st_eq(hash, X.file[i].hash)) { pl_rmtree(part); return fail("What was read back from the stick is not what was written. Do not trust this stick. The session is still on the unit."); }
    X.done++;
  }
  if (X.stop || pl_rename(part, final)) goto bad;
  pl_lock(); st_copy(X.target, sizeof X.target, final); pl_unlock();
  return 0;
bad:
  { const char *why = trouble(); pl_rmtree(part); return fail(why); }
}

/* ---- the thread ------------------------------------------------------------------------------------------------- */

static void worker(void *arg)
{
  int make = arg != 0, rc = 0;
  if (make) {
    rc = make_all();
    pl_lock();
    if (rc && X.stop && !X.error[0]) st_copy(X.error, sizeof X.error, "Stopped.");
    X.phase = rc ? X_FAILED : X.write_after ? X_WRITING : X_READY;
    pl_unlock();
    if (rc) { char p[400]; X.files = 0; local(p, sizeof p, ""); pl_rmtree(p); return; }
    if (!X.write_after) return;
  }
  rc = write_all();
  pl_log(rc ? "export: not written" : "export: %u files written to %s and checked", X.files, X.target);
  pl_lock(); X.phase = rc ? X_READY : X_DONE; X.step[0] = 0; pl_unlock();      /* what was made is still there: it can be tried again */
}

void export_init(void)
{
  char p[400];
  local(p, sizeof p, "");
  pl_rmtree(p);                                        /* what an export left behind when the power went */
}

const char *export_start(const char *q, int (*query)(const char *q, const char *key, char *out, u32 cap))
{
  static const char *const FLAG[15] = { "recordings", "events", "notes", "ihu", "logs", "html", "pdf", "txt", "csv", "json", "zip", "hideVin", "hideSerial", "hideOdo", "write" };
  int *at[15], write_after = 0, i;
  export_what w;
  char t[60];
  memset(&w, 0, sizeof w);
  at[0] = &w.recordings; at[1] = &w.events; at[2] = &w.notes; at[3] = &w.ihu; at[4] = &w.logs; at[5] = &w.html; at[6] = &w.pdf; at[7] = &w.txt; at[8] = &w.csv; at[9] = &w.json; at[10] = &w.zip;
  at[11] = &w.hide_vin; at[12] = &w.hide_serial; at[13] = &w.hide_odo; at[14] = &write_after;
  if (query(q, "id", t, sizeof t) && !ses_valid(t)) return "There is no such session.";
  if (!t[0]) return "Which session?";
  st_copy(w.session, sizeof w.session, t);
  query(q, "scan", t, sizeof t);
  if (t[0] && !(ses_file_valid(t) && st_starts(t, "scan-"))) return "There is no such scan.";
  st_copy(w.scan, sizeof w.scan, t);
  query(q, "beforeSession", t, sizeof t);
  if (t[0]) {
    if (!ses_valid(t)) return "There is no such earlier session.";
    st_copy(w.before_session, sizeof w.before_session, t);
    query(q, "beforeScan", t, sizeof t);
    if (!(ses_file_valid(t) && st_starts(t, "scan-"))) return "There is no such earlier scan.";
    st_copy(w.before_scan, sizeof w.before_scan, t);
  }
  for (i = 0; i < 15; i++) *at[i] = query(q, FLAG[i], t, sizeof t) && st_eq(t, "1");
  if (!(w.html || w.pdf || w.txt || w.csv || w.json)) return "Choose at least one format.";
  query(q, "stick", t, sizeof t);
  pl_lock();
  if (X.phase == X_MAKING || X.phase == X_WRITING) { pl_unlock(); return "An export is running already."; }
  memset(&X, 0, sizeof X);
  X.w = w; X.write_after = write_after; X.phase = X_MAKING;
  st_copy(X.stick, sizeof X.stick, t);
  pl_unlock();
  if (pl_thread(worker, &X)) { X.phase = X_IDLE; return "The export could not be started."; }
  return 0;
}

const char *export_write_to(const char *stick)
{
  pl_lock();
  if (X.phase != X_READY && X.phase != X_DONE) { pl_unlock(); return "There is nothing to write yet."; }
  if (stick[0]) st_copy(X.stick, sizeof X.stick, stick);
  X.phase = X_WRITING; X.stop = 0; X.error[0] = 0; X.target[0] = 0;
  pl_unlock();
  if (pl_thread(worker, 0)) { X.phase = X_READY; return "The export could not be started."; }
  return 0;
}

void export_stop(void)
{
  pl_lock();
  if (X.phase == X_MAKING || X.phase == X_WRITING) X.stop = 1;
  else { char p[400]; local(p, sizeof p, ""); pl_rmtree(p); memset(&X, 0, sizeof X); }
  pl_unlock();
}

void export_state_json(st_buf *b)
{
  static const char *const N[] = { "idle", "making", "ready", "writing", "done", "failed" };
  sb_fmt(b, "{\"phase\":\"%s\",\"done\":%u,\"total\":%u,\"kb\":%u,\"files\":%u,\"step\":", N[X.phase], X.done, X.total, X.kb, X.files); sb_json(b, X.step);
  sb_str(b, ",\"error\":"); sb_json(b, X.error);
  sb_str(b, ",\"target\":"); sb_json(b, X.target);
  sb_str(b, ",\"session\":"); sb_json(b, X.w.session); sb_str(b, "}");
}

/* the list of files, and the report as text whatever formats were chosen */
void export_preview_json(st_buf *b)
{
  u32 i, n = 0;
  char p[400], *text;
  sb_str(b, "{\"files\":[");
  pl_lock();
  for (i = 0; i < X.files; i++) { sb_str(b, i ? ",{\"name\":" : "{\"name\":"); sb_json(b, X.file[i].name); sb_fmt(b, ",\"kb\":%u}", (X.file[i].size + 1023u) / 1024u); }
  pl_unlock();
  local(p, sizeof p, "report.txt");
  text = pl_read_all(p, &n, 1u << 20);
  if (text && n > 30000) { n = 30000; while (n && ((u8)text[n] & 0xC0) == 0x80) n--; text[n] = 0; }
  sb_str(b, "],\"text\":"); sb_json(b, text ? text : ""); sb_str(b, "}");
  pl_free(text);
}
