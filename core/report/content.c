/* content.c - what a report says, in order. How it looks is up to the writers. */
#include "report/report.h"
#include "diag/diag.h"
#include "platform/platform.h"

static void both(doc *d, const char *a, const char *b)
{
  static const u8 W[2] = { 34, 66 };
  const char *c[2];
  if (!b || !b[0]) return;
  c[0] = a; c[1] = b;
  d->row(d, c, W, 2, 0);
}

static u32 length(js_node *n) { u32 k = 0; for (n = n ? n->child : 0; n; n = n->next) k++; return k; }

static void join(js_node *list, const char *between, char *out, u32 cap)
{
  js_node *k;
  out[0] = 0;
  for (k = list ? list->child : 0; k; k = k->next) { if (out[0]) st_cat(out, cap, between); st_cat(out, cap, k->str ? k->str : ""); }
}

const char *ident_shown(const report_src *s, js_node *i)
{
  const char *label = js_str(i, "label", ""), *v = js_str(i, "value", "");
  if (st_eq(label, "VIN") && s->w->hide_vin) return "[removed]";
  if (st_starts(label, "Serial") && s->w->hide_serial) return "[removed]";
  return v;
}

static const char *ident_of(const report_src *s, js_node *m, const char *part)
{
  js_node *k = js_get(m, "ident");
  for (k = k ? k->child : 0; k; k = k->next) if (st_find(js_str(k, "label", ""), part)) return ident_shown(s, k);
  return "";
}

static void odo_text(const report_src *s, js_node *o, char *out, u32 cap)
{
  js_node *k = js_get(o, "odoKm");
  if (s->w->hide_odo) st_copy(out, cap, "[removed]");
  else if (k && k->type == JS_NUM) st_fmt(out, cap, "%u km", k->num ? k->num : (u32)st_atof(k->str));
  else st_copy(out, cap, "Not read");
}

static void code_name(js_node *c, char *out, u32 cap)
{
  const char *f = js_str(c, "ftb", "");
  st_fmt(out, cap, "%s%s%s", js_str(c, "code", "?"), f[0] ? "-" : "", f);
}

static const char *title_of(js_node *c) { const char *t = js_str(c, "title", ""); return t[0] ? t : js_bool(c, "standard", 0) ? "No title in this app's list" : "Defined by the maker; no public meaning"; }

/* ---- fault codes ------------------------------------------------------------------------------------ */

static void bullet_list(doc *d, js_node *e, const char *key, const char *what)
{
  char t[1400];
  js_node *k = js_get(e, key);
  if (!length(k)) return;
  st_fmt(t, sizeof t, "%s: ", what);
  for (k = k->child; k; k = k->next) { st_cat(t, sizeof t, k->str ? k->str : ""); st_cat(t, sizeof t, k->next ? " / " : ""); }
  d->para(d, P_TEXT, t);
}

static int said_before(js_node *scan, js_node *c)
{
  js_node *m, *k;
  for (m = js_get(scan, "modules"), m = m ? m->child : 0; m; m = m->next) for (k = js_get(m, "dtcs"), k = k ? k->child : 0; k; k = k->next) { if (k == c) return 0; if (st_eq(js_str(k, "code", ""), js_str(c, "code", ""))) return 1; }
  return 0;
}

static void one_code(doc *d, js_node *scan, js_node *m, js_node *c)
{
  static const u8 W[3] = { 50, 25, 25 }, X[2] = { 34, 66 };
  static const char *const HEAD[3] = { "Value when the code was set", "Value", "Unit" };
  char t[400], st[120];
  js_node *f = js_get(c, "freeze"), *x = js_get(c, "extra"), *g, *k;
  code_name(c, st, sizeof st);
  st_fmt(t, sizeof t, "%s  %s", st, js_str(m, "code", ""));
  d->head(d, 3, t);
  d->para(d, P_TEXT, title_of(c));
  if (js_str(c, "ftbText", "")[0]) { st_fmt(t, sizeof t, "Kind of failure: %s.", js_str(c, "ftbText", "")); d->para(d, P_TEXT, t); }
  join(js_get(c, "status"), ", ", st, sizeof st);
  st_fmt(t, sizeof t, "Status: %s%s%s. Code as sent: %s.", st[0] ? st : "none reported", js_str(c, "statusByte", "")[0] ? ", status byte " : "", js_str(c, "statusByte", ""), js_str(c, "raw", ""));
  d->para(d, P_SMALL, t);
  if (said_before(scan, c)) d->para(d, P_TEXT, "What it means in general: see the same code above.");
  else if ((g = guide_find(js_str(c, "code", ""))) != 0) {
    st_fmt(t, sizeof t, "In general: %s", js_str(g, "means", ""));
    d->para(d, P_TEXT, t);
    bullet_list(d, g, "causes", "Possible causes");
    bullet_list(d, g, "checks", "Safe checks");
    t[0] = 0;
    for (k = js_get(g, "live"), k = k ? k->child : 0; k; k = k->next) { int s = sig_find(k->str ? k->str : ""); if (s >= 0) { st_cat(t, sizeof t, t[0] ? ", " : "Values to watch: "); st_cat(t, sizeof t, SIG[s].name); } }
    if (t[0]) { st_cat(t, sizeof t, "."); d->para(d, P_TEXT, t); }
  }
  if (length(f)) {
    d->row(d, HEAD, W, 3, 1);
    for (k = f->child; k; k = k->next) { const char *r[3]; r[0] = js_str(k, "name", ""); r[1] = js_str(k, "value", ""); r[2] = js_str(k, "unit", ""); d->row(d, r, W, 3, 0); }
    d->endtable(d);
  }
  if (length(x)) {
    for (k = x->child; k; k = k->next) { const char *r[2]; r[0] = js_str(k, "label", ""); r[1] = js_str(k, "hex", ""); d->row(d, r, X, 2, 0); }
    d->endtable(d);
  }
}

static u32 codes(doc *d, const report_src *s)
{
  static const u8 W[4] = { 15, 13, 46, 26 };
  static const char *const HEAD[4] = { "Code", "Module", "Title", "Status" };
  js_node *m, *c;
  u32 n = 0;
  int pass;
  d->head(d, 1, "Fault codes");
  for (pass = 0; pass < 2; pass++) {
    for (m = js_get(s->scan, "modules"), m = m ? m->child : 0; m; m = m->next) for (c = js_get(m, "dtcs"), c = c ? c->child : 0; c; c = c->next) {
      if (pass) one_code(d, s->scan, m, c);
      else {
        char a[24], st[120];
        const char *r[4];
        if (!n++) d->row(d, HEAD, W, 4, 1);
        code_name(c, a, sizeof a);
        join(js_get(c, "status"), ", ", st, sizeof st);
        r[0] = a; r[1] = js_str(m, "code", ""); r[2] = title_of(c); r[3] = st;
        d->row(d, r, W, 4, 0);
      }
    }
    if (!pass && n) { d->endtable(d); d->head(d, 2, "Each code"); d->para(d, P_SMALL, "What is said in general, the possible causes and the checks are this project's own general advice about standardised codes. They are not from Volvo and not about this vehicle in particular."); }
    if (!n) break;
  }
  if (!n) d->para(d, P_TEXT, "No fault codes in the modules that were read. That says nothing about modules that were not read: see the coverage above.");
  return n;
}

/* ---- comparison ----------------------------------------------------------------------------------------- */

static js_node *same_code(js_node *scan, const char *module, const char *raw)
{
  js_node *m, *c;
  for (m = js_get(scan, "modules"), m = m ? m->child : 0; m; m = m->next) if (st_eq(js_str(m, "code", ""), module))
    for (c = js_get(m, "dtcs"), c = c ? c->child : 0; c; c = c->next) if (st_eq(js_str(c, "raw", ""), raw)) return c;
  return 0;
}

static int was_read(js_node *scan, const char *module)
{
  js_node *m;
  for (m = js_get(scan, "modules"), m = m ? m->child : 0; m; m = m->next) if (st_eq(js_str(m, "code", ""), module)) return js_bool(js_get(m, "read"), "stored", 0);
  return 0;
}

static void compare(doc *d, const report_src *s)
{
  static const u8 W[4] = { 18, 14, 14, 54 };
  static const char *const HEAD[4] = { "", "Code", "Module", "Title" };
  js_node *m, *c;
  u32 n = 0;
  int way;
  char t[200], a[24];
  if (!s->before) return;
  d->head(d, 1, "Compared with an earlier scan");
  st_fmt(t, sizeof t, "Earlier: %s. This one: %s.", js_str(s->before, "started", "?"), js_str(s->scan, "started", "?"));
  d->para(d, P_TEXT, t);
  for (way = 0; way < 2; way++) {
    js_node *from = way ? s->before : s->scan, *to = way ? s->scan : s->before;
    for (m = js_get(from, "modules"), m = m ? m->child : 0; m; m = m->next) for (c = js_get(m, "dtcs"), c = c ? c->child : 0; c; c = c->next) {
      const char *mod = js_str(m, "code", ""), *r[4];
      int there = same_code(to, mod, js_str(c, "raw", "")) != 0;
      if (way && there) continue;
      if (!n++) d->row(d, HEAD, W, 4, 1);
      code_name(c, a, sizeof a);
      r[0] = there ? "Still there" : !was_read(to, mod) ? "Not comparable" : way ? "No longer there" : "New";
      r[1] = a; r[2] = mod; r[3] = title_of(c);
      d->row(d, r, W, 4, 0);
    }
  }
  if (n) d->endtable(d); else d->para(d, P_TEXT, "Neither scan found a fault code.");
  d->para(d, P_SMALL, "\"Not comparable\": the module was read in only one of the two scans. \"No longer there\" can also mean that the codes were cleared.");
}

/* ---- recordings and events ---------------------------------------------------------------------------------- */

static void recording(doc *d, const report_src *s, js_node *item)
{
  static const u8 W[6] = { 40, 12, 12, 12, 12, 12 };
  static const char *const HEAD[6] = { "Value", "Unit", "Lowest", "Highest", "Average", "Readings" };
  const char *file = js_str(item, "file", "");
  char p[400], f[40], ids[300], t[300], num[16];
  char *text;
  u32 n = 0, at = 0;
  js_arena a;
  js_node *o, *k, *list;
  st_fmt(f, sizeof f, "%s.json", file);
  ses_path(p, sizeof p, s->w->session, f);
  text = pl_read_all(p, &n, 65536);
  o = text ? js_parse(text, n, &a) : 0;
  if (!o) { pl_free(text); return; }
  st_fmt(t, sizeof t, "%s: %s", file, js_str(o, "text", ""));
  d->head(d, 2, t);
  st_fmt(t, sizeof t, "Started %s, %u s, %s%s%s.", js_str(o, "started", "?"), js_num(o, "seconds", 0), js_str(o, "outcome", ""), js_str(o, "why", "")[0] ? ": " : "", js_str(o, "why", ""));
  d->para(d, P_SMALL, t);
  list = js_get(o, "signals");
  for (k = list ? list->child : 0; k; ) {               /* six at a time, as rec_read_json takes them */
    js_arena ra;
    js_node *r, *x, *y, *first = k;
    st_buf b;
    ids[0] = 0;
    for (n = 0; k && n < 6; k = k->next, n++) { if (n) st_cat(ids, sizeof ids, ","); st_cat(ids, sizeof ids, js_str(k, "id", "")); }
    sb_init(&b);
    rec_read_json(&b, s->w->session, file, ids, 0, 0, 160);
    r = b.p && !b.failed ? js_parse(b.p, b.len, &ra) : 0;
    if (r) {
      if (!at++) d->row(d, HEAD, W, 6, 1);
      for (x = js_get(r, "series"), x = x ? x->child : 0, y = first; x && y; x = x->next, y = y->next) {
        const char *c[6];
        js_node *lo = js_get(x, "min"), *hi = js_get(x, "max"), *av = js_get(x, "avg");
        char v[3][24];
        int i;
        for (i = 0; i < 3; i++) { js_node *q = i == 0 ? lo : i == 1 ? hi : av; const char *e; u32 w = 0; for (e = q ? q->str : ""; (st_isdigit(*e) || *e == '.' || *e == '-') && w < 23; e++) v[i][w++] = *e; v[i][w] = 0; }
        st_fmt(num, sizeof num, "%u", js_num(x, "count", 0));
        c[0] = js_str(y, "name", ""); c[1] = js_str(y, "unit", ""); c[2] = v[0]; c[3] = v[1]; c[4] = v[2]; c[5] = num;
        d->row(d, c, W, 6, 0);
      }
      if (!k) d->endtable(d);
      js_free(&ra);
    }
    sb_free(&b);
  }
  for (k = list ? list->child : 0, at = 0; k && at < 16; k = k->next, at++) {      /* one chart for each value: different units never share an axis */
    js_arena ra;
    js_node *r;
    st_buf b;
    sb_init(&b);
    rec_read_json(&b, s->w->session, file, js_str(k, "id", ""), 0, 0, 160);
    r = b.p && !b.failed ? js_parse(b.p, b.len, &ra) : 0;
    if (r) {
      js_node *x = js_get(r, "series");
      if (x && x->child && js_num(x->child, "count", 0) > 1) d->chart(d, js_str(k, "name", ""), js_str(k, "unit", ""), js_get(x->child, "points"), js_get(r, "marks"), js_num(r, "lengthMs", 1));
      js_free(&ra);
    }
    sb_free(&b);
  }
  js_free(&a);
  pl_free(text);
}

/* ---- the whole ------------------------------------------------------------------------------------------------ */

static void modules(doc *d, const report_src *s)
{
  static const u8 W[5] = { 12, 9, 17, 22, 40 };
  static const char *const HEAD[5] = { "Module", "Address", "Hardware", "Software", "Result" };
  js_node *m;
  u32 n = 0;
  d->head(d, 1, "Modules");
  for (m = js_get(s->scan, "modules"), m = m ? m->child : 0; m; m = m->next) {
    const char *r[5];
    if (!n++) d->row(d, HEAD, W, 5, 1);
    r[0] = js_str(m, "code", ""); r[1] = js_str(m, "address", "");
    r[2] = ident_of(s, m, "Hardware"); if (!r[2][0]) r[2] = "-";
    r[3] = ident_of(s, m, "Software"); if (!r[3][0]) r[3] = ident_of(s, m, "Calibration ID"); if (!r[3][0]) r[3] = "-";
    r[4] = js_str(m, "stateText", "");
    d->row(d, r, W, 5, 0);
  }
  if (n) d->endtable(d);
}

void report_write(doc *d, const report_src *s)
{
  char t[600], u[80];
  js_node *k, *m;
  u32 asked = 0, read = 0, n;
  int sim = js_bool(s->info, "simulated", 0);
  st_fmt(t, sizeof t, "%s, made %s", js_str(s->info, "name", ""), s->created);
  d->begin(d, "Vehicle diagnostics report", t, sim);
  if (sim) d->para(d, P_WARN, "SIMULATED DATA. Nothing in this report comes from a vehicle.");

  both(d, "Vehicle identification number", s->w->hide_vin ? "[removed]" : js_str(s->info, "vin", "")[0] ? js_str(s->info, "vin", "") : "Not read");
  odo_text(s, s->scan ? s->scan : s->info, u, sizeof u); both(d, "Odometer", u);
  both(d, "Session", js_str(s->info, "id", ""));
  both(d, "Started", js_str(s->info, "started", ""));
  if (s->scan) {
    st_fmt(t, sizeof t, "%s scan, %s, %s", js_str(s->scan, "kind", ""), js_str(s->scan, "started", ""), js_str(s->scan, "outcome", "")); both(d, "Scan", t);
    st_fmt(t, sizeof t, "%s; %s", js_str(s->scan, "link", ""), js_str(s->scan, "linkText", "")); both(d, "Connection", t);
    both(d, "Titles of the codes from", js_str(s->scan, "titles", ""));
  }
  st_fmt(t, sizeof t, "%s, general advice %s, data format %u", APP_NAME " " ST_VERSION, guide_version(), SCHEMA); both(d, "Made with", t);
  both(d, "Times", "UTC, by the head unit's clock");
  d->endtable(d);

  if (s->scan) {
    for (m = js_get(s->scan, "modules"), m = m ? m->child : 0; m; m = m->next) { asked++; read += (u32)js_bool(js_get(m, "read"), "stored", 0); }
    d->head(d, 1, "Summary");
    st_fmt(t, sizeof t, "%u different fault codes, %u of them active now. The fault memory of %u of %u modules was read.", js_num(s->scan, "faults", 0), js_num(s->scan, "active", 0), read, asked);
    d->para(d, st_eq(js_str(s->scan, "outcome", ""), "complete") ? P_TEXT : P_WARN, t);
    if (!st_eq(js_str(s->scan, "outcome", ""), "complete")) d->para(d, P_WARN, "This scan was not finished. What is missing here may still be there in the vehicle.");
    if ((k = js_get(s->scan, "mil")) != 0) {
      st_fmt(t, sizeof t, "Engine warning lamp: %s.", k->num ? "requested by the engine module" : "off"); d->para(d, P_TEXT, t);
      t[0] = 0;
      for (n = 0, k = js_get(s->scan, "monitors"), k = k ? k->child : 0; k; k = k->next) if (!js_bool(k, "complete", 1)) { st_cat(t, sizeof t, n++ ? ", " : "Self-tests of the engine module that are not finished: "); st_cat(t, sizeof t, js_str(k, "name", "")); }
      if (n) { st_cat(t, sizeof t, "."); d->para(d, P_TEXT, t); }
    }
    codes(d, s);
    compare(d, s);
    modules(d, s);
  } else d->para(d, P_TEXT, "This session has no scan.");

  for (n = 0, k = s->items ? s->items->child : 0; k && s->w->recordings; k = k->next) if (st_eq(js_str(k, "type", ""), "recording")) { if (!n++) d->head(d, 1, "Recordings"); recording(d, s, k); }
  for (n = 0, k = s->items ? s->items->child : 0; k && s->w->events; k = k->next) if (st_eq(js_str(k, "type", ""), "event")) { if (!n++) d->head(d, 1, "Kept by the black box"); recording(d, s, k); }

  if (s->w->notes && length(s->notes)) {
    d->head(d, 1, "Notes");
    for (k = s->notes->child; k; k = k->next) { d->para(d, P_SMALL, js_str(k, "time", "")); d->para(d, P_TEXT, js_str(k, "text", "")); }
  }

  if (s->w->ihu && s->ihu) {
    d->head(d, 1, "Head unit");
    both(d, "System", js_str(s->ihu, "os", "")); both(d, "Board", js_str(s->ihu, "board", ""));
    st_fmt(t, sizeof t, "%u of %u MB free", js_num(s->ihu, "memFreeMb", 0), js_num(s->ihu, "memTotalMb", 0)); both(d, "Memory", t);
    for (k = js_get(s->ihu, "volumes"), k = k ? k->child : 0; k; k = k->next) {
      st_fmt(t, sizeof t, "%s, %u of %u MB free", js_str(k, "path", ""), js_num(k, "freeMb", 0), js_num(k, "totalMb", 0));
      both(d, js_str(k, "name", ""), t);
    }
    st_fmt(t, sizeof t, "%u", length(js_get(s->ihu, "packages"))); both(d, "Installed app packages", t);
    st_fmt(t, sizeof t, "%u", length(js_get(s->ihu, "processes"))); both(d, "Running programs", js_bool(s->ihu, "processesReadable", 0) ? t : "Not readable");
    st_fmt(t, sizeof t, "%u", length(js_get(s->ihu, "dumps"))); both(d, "Crash dump files", t);
    d->endtable(d);
  }

  d->head(d, 1, "What this report cannot tell");
  d->para(d, P_TEXT, "Fault codes point to where a module noticed something, not to the part that is broken. A module that is not listed as answered was not checked. Values under identifiers of Volvo's own were decoded from public recordings of other cars and may be read wrongly on this one.");
  d->para(d, P_TEXT, "Not available to this app, and therefore not checked: injector corrections, cylinder balance, soot and ash mass, gearbox slip, battery health, oil ageing, current drawn while the vehicle sleeps, load and error counters of the vehicle's networks, processor temperature and audio faults of the head unit.");
  d->para(d, P_SMALL, "This app only reads. It did not clear codes, change settings or start tests. It is not made or approved by Volvo.");
  d->end(d);
}
