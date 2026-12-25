/* record.c - recordings, and the black box that keeps what was read around a fault.
 *
 * Both are kept as a list of lines, in the order things were read:
 *   <ms since the start>,<number of the signal in the list of the .json>,<value>     (no value: the module said "none")
 *   <ms>,m,<text>        a marker; "Paused" and "Continued" are markers too
 * A line is written once and never changed, so a power cut costs the last seconds and nothing else. */
#include "diag/diag.h"
#include "platform/platform.h"

typedef struct { const char *id, *name, *text, *ids; } preset;
static const preset PRESET[] = {
  { "engine", "Engine", "The basics of how the engine runs", "rpm,load,coolant,oil_temp,maf,map,torque_is" },
  { "air", "Turbo and EGR", "Requested against actual", "rpm,boost_want,boost_is,map,vgt_want,vgt_is,egr_want,egr_is,egr_cmd,egr_err2" },
  { "fuel", "Fuel pressure", "Requested against actual", "rpm,load,rail_want,rail_is,rail_diff,rail,rail_abs,fuel_rate" },
  { "dpf", "Particulate filter", "Regeneration and exhaust", "regen_on,regen_due,dpf_dp,dpf_t_in,dpf_t_out,egt1,egt2,rpm" },
  { "battery", "Battery and charging", "Voltage against engine speed", "bat_v,bat_soc,bat_a,volts,batt_adapter,rpm" },
  { "gearbox", "Gearbox", "Oil temperature, gear and ratio", "tcm_t,tcm_gear,tcm_want,tcm_is,speed,rpm" },
  { "ihu", "Head unit", "Processor and memory of this unit", "ihu_cpu,ihu_mem" },
  { "network", "Link", "How well the vehicle answers", "link_ms,link_lost,volts" } };

#define REC_SIGS 16
static struct {
  int on, paused, sim;
  char ses[40], name[24], preset[32];
  int sig[REC_SIGS];
  u32 n, t0, unix_start, lines, bytes, next_write, paused_ms, paused_at;
  double sum[REC_SIGS], lo[REC_SIGS], hi[REC_SIGS];
  u32 count[REC_SIGS];
  double room_kb;
  char why[120];
} R;
static char g_out[24576];
static u32 g_out_n;
static int g_out_full;

static void out_line(u32 ms, const char *what, const char *value)
{
  char t[260];
  int n = st_fmt(t, sizeof t, "%u,%s,%s\n", ms, what, value);
  if (g_out_n + (u32)n > sizeof g_out) { g_out_full = 1; return; }
  memcpy(g_out + g_out_n, t, (u32)n);
  g_out_n += (u32)n;
  R.lines++;
}

static u32 rec_ms(void) { return (R.paused ? R.paused_at : pl_ticks()) - R.t0 - R.paused_ms; }

static int slot_of(u32 sig) { u32 i; for (i = 0; i < R.n; i++) if (R.sig[i] == (int)sig) return (int)i; return -1; }

int rec_wants(u32 sig) { return R.on && !R.paused && slot_of(sig) >= 0; }

static void put_signals(st_buf *b, const int *sig, u32 n, const u32 *count, const double *lo, const double *hi, const double *sum)
{
  u32 i;
  sb_str(b, "\"signals\":[");
  for (i = 0; i < n; i++) {
    const sig_def *s = &SIG[sig[i]];
    sb_fmt(b, "%s{\"id\":\"%s\",\"name\":", i ? "," : "", s->id); sb_json(b, s->name);
    sb_str(b, ",\"unit\":"); sb_json(b, s->unit);
    if (count) {
      sb_fmt(b, ",\"count\":%u", count[i]);
      if (count[i]) { sb_str(b, ",\"min\":"); sb_real(b, lo[i], s->dec); sb_str(b, ",\"max\":"); sb_real(b, hi[i], s->dec); sb_str(b, ",\"avg\":"); sb_real(b, sum[i] / count[i], s->dec); }
    }
    sb_str(b, "}");
  }
  sb_str(b, "]");
}

static int rec_save(const char *outcome)
{
  st_buf b;
  char p[400], f[40], t[40];
  int rc;
  sb_init(&b);
  st_time(t, sizeof t, R.unix_start, 0);
  sb_fmt(&b, "{\"schema\":%u,\"type\":\"recording\",\"kind\":\"%s\",\"text\":", SCHEMA, R.preset[0] ? "preset" : "own"); sb_json(&b, R.preset[0] ? R.preset : "Own choice");
  sb_fmt(&b, ",\"simulated\":%s,\"started\":\"%s\",\"startedUnix\":%u,\"seconds\":%u,\"lines\":%u,\"outcome\":\"%s\",\"why\":", R.sim ? "true" : "false", t, R.unix_start, rec_ms() / 1000u, R.lines, outcome);
  sb_json(&b, R.why); sb_str(&b, ",");
  put_signals(&b, R.sig, R.n, R.count, R.lo, R.hi, R.sum);
  sb_str(&b, "}");
  st_fmt(f, sizeof f, "%s.json", R.name);
  ses_path(p, sizeof p, R.ses, f);
  rc = b.failed ? -1 : pl_write_all(p, b.p, b.len);
  sb_free(&b);
  return rc;
}

/* what has gathered goes to the file */
static int rec_write(void)
{
  char p[400], f[40];
  pl_file h;
  int rc = -1;
  pl_lock();
  if (g_out_n) {
    st_fmt(f, sizeof f, "%s.csv", R.name);
    ses_path(p, sizeof p, R.ses, f);
    if ((h = pl_open(p, PL_APPEND)) != 0) { rc = pl_write(h, g_out, g_out_n) || pl_flush(h) ? -1 : 0; pl_close(h); }
    R.bytes += g_out_n;
    g_out_n = 0;
  } else rc = 0;
  pl_unlock();
  return rc;
}

const char *rec_start(const char *preset_id, const char *ids)
{
  u32 i, n = 0;
  double mb, free_mb = 0, total = 0;
  const char *list = ids, *name = "";
  char id[32], p[300];
  if (preset_id && preset_id[0]) {
    for (i = 0; i < sizeof PRESET / sizeof *PRESET; i++) if (st_eq(PRESET[i].id, preset_id)) { list = PRESET[i].ids; name = PRESET[i].name; break; }
    if (!name[0]) return "There is no such preset.";
  }
  mb = ses_used_mb();
  if (mb >= S.max_mb) return "The space set for sessions is used up. Delete old sessions, or allow more in the settings.";
  st_fmt(p, sizeof p, "%s", g_data);
  if (!pl_space(p, &free_mb, &total) && free_mb < 20) return "The unit has less than 20 MB free.";
  pl_lock();
  if (R.on) { pl_unlock(); return "A recording is running already."; }
  memset(&R, 0, sizeof R);
  for (; *list && n < REC_SIGS; list += *list == ',') {
    u32 k = 0;
    int s;
    while (*list && *list != ',') { if (k + 1 < sizeof id) id[k++] = *list; list++; }
    id[k] = 0;
    s = sig_find(id);
    if (s >= 0 && vehicle_offers((u32)s) == 1 && slot_of((u32)s) < 0) { R.sig[n++] = s; R.n = n; }
  }
  if (!n) { pl_unlock(); return V.phase == V_ON ? "This vehicle offers none of these values." : "Connect to the vehicle first."; }
  if (ses_open()) { pl_unlock(); return "The session could not be made on this unit's storage."; }
  st_copy(R.ses, sizeof R.ses, ses_now());
  st_fmt(R.name, sizeof R.name, "rec-%02u", ses_next(R.ses, "rec"));
  st_copy(R.preset, sizeof R.preset, name);
  R.sim = vehicle_simulated();
  R.t0 = pl_ticks(); R.unix_start = pl_unix();
  R.next_write = R.t0 + 3000;
  R.room_kb = (S.max_mb - mb) * 1024;
  if (free_mb > 20 && (free_mb - 20) * 1024 < R.room_kb) R.room_kb = (free_mb - 20) * 1024;
  g_out_n = 0; g_out_full = 0;
  if (rec_save("running")) { pl_unlock(); return "The recording could not be saved on this unit's storage."; }
  R.on = 1;
  pl_unlock();
  pl_log("recording %s/%s: %u values", R.ses, R.name, n);
  return 0;
}

const char *rec_pause(int on)
{
  const char *e = 0;
  pl_lock();
  if (!R.on) e = "Nothing is being recorded.";
  else if (on && !R.paused) { out_line(rec_ms(), "m", "Paused"); R.paused_at = pl_ticks(); R.paused = 1; }
  else if (!on && R.paused) { R.paused_ms += pl_ticks() - R.paused_at; R.paused = 0; out_line(rec_ms(), "m", "Continued"); }
  pl_unlock();
  return e;
}

const char *rec_mark(const char *text)
{
  char t[200];
  u32 i;
  const char *e = 0;
  st_copy(t, sizeof t, text[0] ? text : "Marker");
  for (i = 0; t[i]; i++) if ((u8)t[i] < 32) t[i] = ' ';
  pl_lock();
  if (!R.on) e = "Nothing is being recorded."; else out_line(rec_ms(), "m", t);
  pl_unlock();
  return e;
}

const char *rec_stop(const char *why)
{
  int bad, off;
  pl_lock();
  if (!R.on) { pl_unlock(); return "Nothing is being recorded."; }
  st_copy(R.why, sizeof R.why, why);
  R.on = 0;
  bad = rec_write();
  if (rec_save(bad ? "incomplete" : "complete")) bad = 1;
  R.paused = 0;
  off = V.phase == V_OFF || V.phase == V_ASLEEP;
  if (off) ses_close();                                /* it had been opened for this recording */
  pl_unlock();
  pl_log("recording %s ended (%s): %u lines", R.name, why[0] ? why : "by the user", R.lines);
  return bad ? "The end of the recording could not be saved." : 0;
}

/* ---- the black box --------------------------------------------------------------------------------- */

static struct { int on; char kind[16], text[160]; u32 at, unix_at, seen; char last[80]; } E;
static struct { int have_count, low, low_armed; double count; } W;

void event_trigger(const char *kind, const char *text)
{
  pl_lock();
  if (!E.on) {
    E.on = 1; E.at = pl_ticks(); E.unix_at = pl_unix(); E.seen++;
    st_copy(E.kind, sizeof E.kind, kind);
    st_copy(E.text, sizeof E.text, text);
    pl_log("black box: %s", text);
  }
  pl_unlock();
}

static void watch(u32 sig, double v)
{
  const char *id = SIG[sig].id;
  char t[160], a[20], b[20];
  if (st_eq(id, "dtc_count")) {
    if (W.have_count && v > W.count) { st_fmt(t, sizeof t, "The engine module counts %u confirmed fault codes, before it was %u", (u32)v, (u32)W.count); event_trigger("fault", t); }
    W.have_count = 1; W.count = v;
  } else if (st_eq(id, "volts") && S.box_volts > 0) {
    int r = sig_find("rpm");
    if (v >= S.box_volts + 0.3) W.low_armed = 1;       /* starting the engine pulls it down as a matter of course: only while it runs */
    if (v < S.box_volts && V.now[r].q == Q_OK && V.now[r].v > 400) W.low++; else W.low = 0;
    if (W.low >= 3 && W.low_armed) {
      W.low_armed = 0;
      st_real(a, sizeof a, v, 1); st_real(b, sizeof b, S.box_volts, 1);
      st_fmt(t, sizeof t, "%s V with the engine running, below the limit of %s V that is set", a, b);
      event_trigger("voltage", t);
    }
  }
}

static void event_write(void)
{
  static int sig[REC_SIGS];
  char p[400], f[40], t[40], line[120], num[40];
  u32 have = g_ring_n < RING ? g_ring_n : RING, i, k, n = 0, lines = 0, first = 0, cut = 0;
  int any = 0, marked = 0;
  st_buf b, j;
  if (!E.on) return;
  E.on = 0;
  sb_init(&b); sb_init(&j);
  pl_lock();
  if (!ses_now()[0]) { pl_unlock(); return; }
  for (i = 0; i <= have; i++) {
    const sample *s = i < have ? &g_ring[(g_ring_n - have + i) % RING] : 0;
    if (s && ((int)(s->ms - (E.at - S.box_before * 1000u)) < 0 || (int)(s->ms - (E.at + S.box_after * 1000u)) > 0)) continue;
    if (s && !any) { any = 1; first = (int)(s->ms - E.at) < 0 ? s->ms : E.at; }
    if (any && !marked && (!s || (int)(s->ms - E.at) >= 0)) { marked = 1; st_fmt(line, sizeof line, "%u,m,", E.at - first); sb_str(&b, line); sb_str(&b, E.text); sb_str(&b, "\n"); }
    if (!s) break;
    for (k = 0; k < n && sig[k] != s->sig; k++) {}
    if (k == n) { if (n == REC_SIGS) { cut++; continue; } sig[n++] = s->sig; }
    if (s->q == Q_OK) st_real(num, sizeof num, s->v, SIG[s->sig].dec > 2 ? SIG[s->sig].dec : 2); else num[0] = 0;
    st_fmt(line, sizeof line, "%u,%u,%s\n", s->ms - first, k, num);
    sb_str(&b, line);
    lines++;
  }
  if (!any) first = E.at;
  st_time(t, sizeof t, E.unix_at - (E.at - first) / 1000u, 0);
  st_fmt(E.last, sizeof E.last, "event-%02u", ses_next(ses_now(), "event"));
  sb_fmt(&j, "{\"schema\":%u,\"type\":\"event\",\"kind\":\"%s\",\"text\":", SCHEMA, E.kind); sb_json(&j, E.text);
  sb_fmt(&j, ",\"simulated\":%s,\"started\":\"%s\",\"startedUnix\":%u,\"triggerMs\":%u,\"seconds\":%u,\"lines\":%u,\"leftOut\":%u,\"outcome\":\"complete\",", vehicle_simulated() ? "true" : "false", t,
         E.unix_at - (E.at - first) / 1000u, E.at - first, (pl_ticks() - first) / 1000u, lines, cut);
  put_signals(&j, sig, n, 0, 0, 0, 0);
  sb_str(&j, "}");
  st_fmt(f, sizeof f, "%s.csv", E.last); ses_path(p, sizeof p, ses_now(), f);
  if (b.failed || j.failed || (b.len && pl_write_all(p, b.p, b.len))) pl_log("black box: could not be saved");
  else { st_fmt(f, sizeof f, "%s.json", E.last); ses_path(p, sizeof p, ses_now(), f); pl_write_all(p, j.p, j.len); }
  pl_unlock();
  sb_free(&b); sb_free(&j);
}

void event_end(void) { event_write(); memset(&W, 0, sizeof W); }

void event_state_json(st_buf *b)
{
  sb_fmt(b, "{\"pending\":%s,\"seen\":%u,\"last\":\"%s\",\"text\":", E.on ? "true" : "false", E.seen, E.last);
  sb_json(b, E.text);
  sb_fmt(b, ",\"before\":%u,\"after\":%u}", S.box_before, S.box_after);
}

/* ---- called by the vehicle thread --------------------------------------------------------------------------- */

void rec_sample(u32 sig, double v, int q)
{
  int k;
  if (q == Q_OK) watch(sig, v);
  if (!R.on || R.paused || (k = slot_of(sig)) < 0) return;
  {
    char what[8], num[40];
    st_fmt(what, sizeof what, "%u", (u32)k);
    if (q == Q_OK) st_real(num, sizeof num, v, SIG[sig].dec > 2 ? SIG[sig].dec : 2); else num[0] = 0;
    out_line(rec_ms(), what, num);
  }
  if (q != Q_OK) return;
  if (!R.count[k] || v < R.lo[k]) R.lo[k] = v;
  if (!R.count[k] || v > R.hi[k]) R.hi[k] = v;
  R.sum[k] += v; R.count[k]++;
}

void rec_tick(void)
{
  if (E.on && pl_ticks() - E.at > S.box_after * 1000u) event_write();
  if (!R.on || (int)(pl_ticks() - R.next_write) < 0) return;
  R.next_write = pl_ticks() + 3000;
  if (rec_write()) { rec_stop("the unit's storage could not be written"); return; }
  if (g_out_full) { rec_stop("the unit's storage was too slow"); return; }
  if (R.bytes / 1024.0 > R.room_kb) rec_stop("the space set for sessions is used up");
}

int rec_on(void) { return R.on && !R.paused; }

void rec_state_json(st_buf *b)
{
  u32 i;
  sb_fmt(b, "{\"on\":%s,\"paused\":%s,\"session\":\"%s\",\"file\":\"%s\",\"seconds\":%u,\"kb\":%u,\"why\":", R.on ? "true" : "false", R.paused ? "true" : "false", R.ses, R.name, R.on ? rec_ms() / 1000u : 0, (R.bytes + g_out_n) / 1024u);
  sb_json(b, R.why); sb_str(b, ",\"name\":"); sb_json(b, R.preset);
  sb_str(b, ",\"signals\":[");
  for (i = 0; i < R.n; i++) sb_fmt(b, "%s\"%s\"", i ? "," : "", SIG[R.sig[i]].id);
  sb_str(b, "]}");
}

void presets_json(st_buf *b)
{
  u32 i;
  sb_str(b, "{\"presets\":[");
  for (i = 0; i < sizeof PRESET / sizeof *PRESET; i++) {
    sb_fmt(b, "%s{\"id\":\"%s\",\"name\":", i ? "," : "", PRESET[i].id); sb_json(b, PRESET[i].name);
    sb_str(b, ",\"text\":"); sb_json(b, PRESET[i].text);
    sb_fmt(b, ",\"signals\":\"%s\"}", PRESET[i].ids);
  }
  sb_str(b, "]}");
}

/* ---- reading one back ------------------------------------------------------------------------------------------ */

int rec_each(const char *session, const char *file, rec_fn fn, void *ctx)
{
  static const u32 CHUNK = 32768;
  char p[400], f[60], *text, *buf;
  int map[REC_SIGS];
  u32 n = 0, i, keep = 0, count = 0;
  js_arena a;
  js_node *o, *k;
  pl_file h;
  int r;
  st_fmt(f, sizeof f, "%s.json", file);
  ses_path(p, sizeof p, session, f);
  text = pl_read_all(p, &n, 65536);
  o = text ? js_parse(text, n, &a) : 0;
  if (!o) { pl_free(text); return -1; }
  if ((k = js_get(o, "signals")) != 0) for (k = k->child; k && count < REC_SIGS; k = k->next) map[count++] = sig_find(js_str(k, "id", ""));
  js_free(&a);
  pl_free(text);
  st_fmt(f, sizeof f, "%s.csv", file);
  ses_path(p, sizeof p, session, f);
  h = pl_open(p, 0);
  if (!h) return 0;                                    /* nothing was read before it ended */
  buf = pl_alloc(CHUNK + 1);
  while (buf && (r = pl_read(h, buf + keep, CHUNK - keep)) > 0) {
    u32 end = keep + (u32)r, at = 0;
    for (;;) {
      u32 e = at, ms = 0, c, s = 0;
      while (e < end && buf[e] != '\n') e++;
      if (e >= end) break;                             /* half a line: with the next piece, or never */
      buf[e] = 0;
      for (c = at; st_isdigit(buf[c]); c++) ms = ms * 10 + (u32)(buf[c] - '0');
      if (c > at && buf[c] == ',') {
        c++;
        if (buf[c] == 'm' && buf[c + 1] == ',') fn(ctx, ms, -1, 0, 0, buf + c + 2);
        else if (st_isdigit(buf[c])) {
          for (; st_isdigit(buf[c]); c++) s = s * 10 + (u32)(buf[c] - '0');
          if (buf[c] == ',' && s < count && map[s] >= 0) fn(ctx, ms, map[s], buf[c + 1] != 0, st_atof(buf + c + 1), "");
        }
      }
      at = e + 1;
    }
    keep = end - at;
    if (keep >= CHUNK) break;                          /* no line is that long: damaged */
    for (i = 0; i < keep; i++) buf[i] = buf[at + i];
  }
  pl_free(buf);
  pl_close(h);
  return 0;
}

#define SLOTS 400
typedef struct { float lo, hi; u32 lo_ms, hi_ms, n; } slot;
typedef struct { u32 from, to, last, slots; int sig[6]; u32 n; slot *s[6]; double sum[6], lo[6], hi[6]; u32 count[6]; st_buf marks; u32 nmarks; } reader;

static void find_end(void *ctx, u32 ms, int sig, int has, double v, const char *text) { reader *r = ctx; (void)sig; (void)has; (void)v; (void)text; if (ms > r->last) r->last = ms; }

static void collect(void *ctx, u32 ms, int sig, int has, double v, const char *text)
{
  reader *r = ctx;
  u32 i;
  slot *s;
  if (sig < 0) {
    if (r->nmarks < 60) { sb_fmt(&r->marks, "%s[%u,", r->nmarks++ ? "," : "", ms); sb_json(&r->marks, text); sb_str(&r->marks, "]"); }
    return;
  }
  if (!has || ms < r->from || ms > r->to) return;
  for (i = 0; i < r->n && r->sig[i] != sig; i++) {}
  if (i == r->n) return;
  s = &r->s[i][(u32)((double)(ms - r->from) * (r->slots - 1) / (r->to > r->from ? r->to - r->from : 1))];
  if (!s->n || v < s->lo) { s->lo = (float)v; s->lo_ms = ms; }
  if (!s->n || v > s->hi) { s->hi = (float)v; s->hi_ms = ms; }
  s->n++;
  if (!r->count[i] || v < r->lo[i]) r->lo[i] = v;
  if (!r->count[i] || v > r->hi[i]) r->hi[i] = v;
  r->sum[i] += v; r->count[i]++;
}

void rec_read_json(st_buf *b, const char *session, const char *file, const char *ids, u32 from_ms, u32 to_ms, u32 points)
{
  reader *rp = pl_alloc(sizeof *rp);                  /* used by the screen and by a report at the same time */
  char id[32];
  u32 i, k;
#define r (*rp)
  if (!rp) { b->failed = 1; return; }
  sb_init(&r.marks);
  while (*ids && r.n < 6) {
    int s;
    for (k = 0; *ids && *ids != ','; ids++) if (k + 1 < sizeof id) id[k++] = *ids;
    if (*ids) ids++;
    id[k] = 0;
    if ((s = sig_find(id)) >= 0 && (r.s[r.n] = pl_alloc(SLOTS * sizeof(slot))) != 0) r.sig[r.n++] = s;
  }
  rec_each(session, file, find_end, &r);
  r.from = from_ms; r.to = to_ms && to_ms < r.last ? to_ms : r.last;
  r.slots = points < 20 ? 20 : points > SLOTS ? SLOTS : points;
  rec_each(session, file, collect, &r);
  sb_fmt(b, "{\"lengthMs\":%u,\"from\":%u,\"to\":%u,\"series\":[", r.last, r.from, r.to);
  for (i = 0; i < r.n; i++) {
    int dec = SIG[r.sig[i]].dec;
    u32 w = 0;
    sb_fmt(b, "%s{\"id\":\"%s\",\"count\":%u", i ? "," : "", SIG[r.sig[i]].id, r.count[i]);
    if (r.count[i]) { sb_str(b, ",\"min\":"); sb_real(b, r.lo[i], dec); sb_str(b, ",\"max\":"); sb_real(b, r.hi[i], dec); sb_str(b, ",\"avg\":"); sb_real(b, r.sum[i] / r.count[i], dec); }
    sb_str(b, ",\"points\":[");
    for (k = 0; k < r.slots; k++) {
      slot *s = &r.s[i][k];
      int up = s->lo_ms <= s->hi_ms;
      if (!s->n) continue;
      sb_fmt(b, "%s[%u,", w++ ? "," : "", up ? s->lo_ms : s->hi_ms); sb_real(b, up ? s->lo : s->hi, dec); sb_str(b, "]");
      if (s->lo_ms != s->hi_ms) { sb_fmt(b, ",[%u,", up ? s->hi_ms : s->lo_ms); sb_real(b, up ? s->hi : s->lo, dec); sb_str(b, "]"); }
    }
    sb_str(b, "]}");
    pl_free(r.s[i]);
  }
  sb_str(b, "],\"marks\":["); if (r.marks.p) sb_str(b, r.marks.p); sb_str(b, "]}");
  sb_free(&r.marks);
#undef r
  pl_free(rp);
}
