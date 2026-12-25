/* vehicle.c - the one thread that talks to the vehicle: connecting, live values, scans, and letting go.
 *
 * It asks one thing at a time and never more often than the setting allows, so the load on the vehicle is known. What
 * is asked for is what somebody wants to see now, what is being recorded, and a small base set. With the engine off it
 * ends the connection after a while: a vehicle that is being asked questions does not go to sleep. */
#include "diag/diag.h"
#include "platform/platform.h"

vehicle V;
sample g_ring[RING];
u32 g_ring_n;

enum { C_NONE, C_CONNECT, C_DISCONNECT, C_FIND, C_CHECK, C_SAVE };
static char g_stick[12];
static int g_files;
static int g_cmd, g_cmd_kind, g_scan_kind;
static u32 g_scan_mod, g_find_ip;
static u32 g_want[SIGS_MAX];                                 /* until when somebody wants it (ticks), 0: nobody */
static u32 g_last[256], g_misses[256];                 /* by parameter: when it was asked for, and how often in vain */
static u32 g_last_did[SIGS_MAX];                             /* the same for Volvo's own identifiers, by signal */
static u32 g_ui_seen, g_all_silent, g_next_try, g_tries, g_next_volts, g_next_did;      /* the last two: 0, at once */
static doip_found g_found[8];
static int g_found_n = -1, g_finding;                  /* -1: never looked */
static char g_found_why[200];

int vehicle_simulated(void) { return V.kind == LINK_SIM && V.phase != V_OFF; }

/* ---- asking ----------------------------------------------------------------------------------- */

static void count_module(int rc);

int ask(u32 to, const u8 *req, u32 n, lk_answers *a)
{
  int rc = link_request(to, req, n, a, 1200);
  if (to >= 0x1000u && to < 0x2000u) count_module(rc);
  if (rc == LK_LOST) { pl_lock(); if (V.phase == V_ON) { V.phase = V_LOST; st_copy(V.message, sizeof V.message, "The connection to the vehicle was lost."); } pl_unlock(); }
  return rc;
}

int by_address(const module *m) { return m->address >= 0x1000u && m->address < 0x2000u; }

int modules_reachable(void)
{
  const lk_adapter *a = link_now();
  return a && a->modules && (V.by_address_ok || V.by_address_silent < 6);
}

/* keeps count of whether asking by address works here at all: six in vain and it is not tried for live values any more */
static void count_module(int rc)
{
  if (rc == LK_OK) V.by_address_ok++;
  else if (rc == LK_SILENT || rc == LK_BAD || rc == LK_UNROUTED) V.by_address_silent++;
}

static int has_pid(const module *m, u8 pid) { return pid && (m->pids[(pid - 1) >> 3] >> (7 - ((pid - 1) & 7)) & 1); }

int ask_live(module *m, u8 pid, u8 *out, u32 cap, u32 *len)
{
  static lk_answers a;
  const lk_adapter *ad = link_now();
  u8 obd[2] = { 0x01, pid }, uds[3] = { 0x22, 0xF4, pid };
  int u = ad && ad->speaks == SPEAKS_UDS, rc = u ? ask(m->address, uds, 3, &a) : ask(0, obd, 2, &a);
  u32 i, k, skip = u ? 3 : 2;
  *len = 0;
  if (rc) return rc;
  for (i = 0; i < a.n; i++) {
    const u8 *d = lk_data(&a, i, &k);
    if (a.part[i].from != m->address || k <= skip) continue;
    if (u ? (d[0] != 0x62 || d[1] != 0xF4 || d[2] != pid) : (d[0] != 0x41 || d[1] != pid)) continue;
    k -= skip;
    if (k > cap) k = cap;
    memcpy(out, d + skip, k);
    *len = k;
    return LK_OK;
  }
  return LK_SILENT;
}

/* ---- live values --------------------------------------------------------------------------------- */

static void take(u32 i, double v, int q)
{
  u32 now = pl_ticks();
  pl_lock();
  V.now[i].q = (u8)q;
  if (q == Q_OK) { V.now[i].v = v; V.now[i].ms = now ? now : 1; V.now[i].at = pl_unix(); }
  if (q == Q_OK || q == Q_INVALID) {
    sample *s = &g_ring[g_ring_n % RING];
    s->ms = now; s->v = (float)v; s->sig = (u8)i; s->q = (u8)q;
    g_ring_n++;
    rec_sample(i, v, q);
  }
  if (q == Q_OK) trend_sample(i, v);
  if (q == Q_OK && (st_eq(SIG[i].id, "odo") || st_eq(SIG[i].id, "odo_dim"))) V.odo = v;
  if (q == Q_OK && st_eq(SIG[i].id, "speed") && v > 5) V.parked = 0;
  pl_unlock();
}

static void take_calc(void)
{
  u32 i;
  for (i = 0; i < SIGS; i++) {
    const sig_def *s = &SIG[i];
    if (s->plus < 0) continue;
    if (V.now[(int)s->plus].q == Q_OK && V.now[(int)s->minus].q == Q_OK && V.now[(int)s->plus].ms != V.now[i].ms)
      take(i, V.now[(int)s->plus].v - V.now[(int)s->minus].v, Q_OK);
  }
}

static void read_pid(u8 pid)
{
  u8 d[32];
  u32 n = 0, i;
  int rc;
  if (V.engine < 0) return;
  g_last[pid] = pl_ticks();
  rc = ask_live(&V.mod[V.engine], pid, d, sizeof d, &n);
  if (rc == LK_STOPPED || rc == LK_LOST) return;
  if (rc) {
    if (++g_misses[pid] >= 3) for (i = 0; i < SIGS; i++) if (SIG[i].pid == pid) take(i, 0, Q_SILENT);
    g_all_silent++;
    return;
  }
  g_misses[pid] = 0;
  g_all_silent = 0;
  for (i = 0; i < SIGS; i++) if (SIG[i].pid == pid) {
    double v = 0;
    int q = sig_decode(&SIG[i], d, n, &v);
    take(i, v, q);
  }
  take_calc();
}

/* what is known without asking the vehicle */
static void local_values(void)
{
  static u32 next, idle, at;
  u32 now = pl_ticks();
  pl_unit u;
  int show = 0;
  u32 i;
  if (next && (int)(now - next) < 0) return;
  next = (now + 5000u) | 1u;
  for (i = 0; i < SIGS; i++) if (sig_local(i) && (rec_wants(i) || (g_want[i] && (int)(g_want[i] - now) > 0))) show = 1;
  if (!show) { at = 0; return; }
  pl_unit_read(&u);
  if (u.idle_ms != PL_NONE && u.cpus != PL_NONE && u.cpus) {
    if (at && now != at) {
      double load = 100.0 - 100.0 * (u.idle_ms - idle) / (double)(now - at) / u.cpus;
      take((u32)sig_find("ihu_cpu"), load < 0 ? 0 : load > 100 ? 100 : load, Q_OK);
    }
    idle = u.idle_ms; at = now;
  }
  if (u.mem_total_kb != PL_NONE && u.mem_total_kb) take((u32)sig_find("ihu_mem"), 100.0 * (u.mem_total_kb - u.mem_free_kb) / u.mem_total_kb, Q_OK);
  if (V.phase == V_ON && link_count(0)) {
    take((u32)sig_find("link_ms"), link_count(3), Q_OK);
    take((u32)sig_find("link_lost"), 100.0 * link_count(1) / link_count(0), Q_OK);
  }
}

static int base_wants(u32 i)                           /* what the overview, the lock and the black box live on */
{
  static const char *const BASE[] = { "rpm", "speed", "volts", "coolant", "oil_temp", "regen_on", "dtc_count", "odo", "odo_dim", "regen_dist" };
  u32 k;
  for (k = 0; k < sizeof BASE / sizeof *BASE; k++) if (st_eq(SIG[i].id, BASE[k])) return 1;
  return 0;
}

static int asked_for(u32 i, u32 now)
{
  u32 k;
  if (rec_wants(i) || (g_want[i] && (int)(g_want[i] - now) > 0)) return 1;
  for (k = 0; k < SIGS; k++) if (SIG[k].plus >= 0 && ((u32)SIG[k].plus == i || (u32)SIG[k].minus == i) && (rec_wants(k) || (g_want[k] && (int)(g_want[k] - now) > 0))) return 1;
  return 0;
}

/* Volvo's own identifiers: one module at a time, all that is due from it. An adapter needs a moment to turn from OBD to a
 * module and back, so with one there are pauses in between. While driving the modules are left in peace, unless it is set
 * otherwise */
static int wanted(u32 i, u32 now) { return base_wants(i) || asked_for(i, now); }

/* how long one of Volvo's values has been due, in ms and at least 1; 0: it is not due */
static u32 did_late(u32 i, u32 now)
{
  const sig_def *d = &SIG[i];
  u32 every = V.now[i].q == Q_SILENT ? 60000u : d->every * 1000u;
  if (!d->did || V.now[i].q == Q_UNSUPPORTED || !wanted(i, now)) return 0;
  if (!g_last_did[i]) return 0x7FFFFFFFu;
  return now - g_last_did[i] < every ? 0 : now - g_last_did[i] - every + 1;
}

static int poll_modules(u32 now)
{
  static lk_answers a;
  u32 i, k, n, to = 0, longest = 0, done = 0;
  int s = sig_find("speed");
  if (!modules_reachable() || (g_next_did && (int)(now - g_next_did) < 0)) return 0;
  if (!S.modules_moving && sig_state((u32)s) == Q_OK && V.now[s].v > 1) return 0;
  for (i = 0; i < SIGS; i++) {                         /* the module that has waited longest, so that each gets its turn */
    u32 late = did_late(i, now);
    if (late > longest) { longest = late; to = SIG[i].to; }
  }
  if (!longest) return 0;
  for (i = 0; i < SIGS; i++) {
    const sig_def *d = &SIG[i];
    u8 q[3];
    int rc;
    if (d->to != to || !did_late(i, now)) continue;
    q[0] = 0x22; q[1] = (u8)(d->did >> 8); q[2] = (u8)d->did;
    rc = ask(to, q, 3, &a);
    if (rc == LK_LOST || rc == LK_STOPPED) return 1;
    for (k = i; k < SIGS; k++) {                       /* one answer can hold several values */
      const u8 *p = rc ? 0 : lk_data(&a, 0, &n);
      double v = 0;
      if (SIG[k].did != d->did || SIG[k].to != to) continue;
      g_last_did[k] = now ? now : 1;
      if (rc) take(k, 0, Q_SILENT);
      else if (p[0] != 0x62) take(k, 0, Q_UNSUPPORTED);
      else { int state = sig_decode(&SIG[k], p + 3, n - 3, &v); take(k, v, state); }
    }
    if (rc) break;                                     /* a silent module: not the rest of it as well */
    if (++done >= 6) break;
  }
  g_next_did = (pl_ticks() + (link_now() && link_now()->speaks == SPEAKS_OBD ? 4000u : 500u)) | 1u;
  return 1;
}

void poll_once(void)
{
  u32 now = pl_ticks(), i, best = 0;
  int best_late = -1;
  if (V.phase != V_ON || V.engine < 0) return;
  if ((!g_next_volts || (int)(now - g_next_volts) >= 0) && link_now() && link_now()->volts) {
    double v;
    g_next_volts = (now + 5000u) | 1u;
    if (link_volts(&v) == 0) { take(SIG_VOLTS_ADAPTER, v, Q_OK); return; }
  }
  if (poll_modules(now)) return;
  for (i = 0; i < SIGS; i++) {
    u8 pid = SIG[i].pid;
    u32 every = SIG[i].every * 1000u;
    int late;
    if (!pid || !has_pid(&V.mod[V.engine], pid) || !wanted(i, now)) continue;
    if (g_misses[pid] >= 3 && every < 30000u) every = 30000u;       /* it does not answer: ask seldom */
    if (st_eq(SIG[i].id, "dtc_count")) every = 10000u;
    if (rec_on() && every < 5000u && !asked_for(i, now)) every = 5000u;      /* what is recorded comes first */
    late = g_last[pid] ? (int)(now - g_last[pid] - every) : 0x3FFFFFFF;
    if (late >= 0 && late > best_late) { best_late = late; best = pid; }
  }
  if (best) read_pid((u8)best);
}

int sig_state(u32 i)
{
  u32 age, limit = SIG[i].every * 3000u + 4000u;
  if (V.now[i].q != Q_OK) return V.phase == V_ON || V.now[i].q != Q_SILENT ? V.now[i].q : Q_NONE;
  age = pl_ticks() - V.now[i].ms;
  return (V.phase == V_ON || (sig_local(i) && SIG[i].id[0] == 'i')) && age <= limit ? Q_OK : Q_STALE;
}

int vehicle_offers(u32 i)
{
  if (sig_local(i) && (SIG[i].id[0] == 'i' || V.phase == V_ON)) return 1;
  if (V.phase != V_ON) return -1;
  if (V.engine < 0 && !SIG[i].did) return 0;
  if (i == SIG_VOLTS_ADAPTER) return link_now() && link_now()->volts ? 1 : 0;
  if (SIG[i].plus >= 0) return vehicle_offers((u32)SIG[i].plus) == 1 && vehicle_offers((u32)SIG[i].minus) == 1;
  if (SIG[i].did) return modules_reachable() && V.now[i].q != Q_UNSUPPORTED;
  if (!has_pid(&V.mod[V.engine], SIG[i].pid)) return 0;
  return V.now[i].q == Q_UNSUPPORTED ? 0 : 1;          /* the parameter is there, but not this value in it */
}

void vehicle_want(u32 i)
{
  u32 t = pl_ticks();
  g_ui_seen = t ? t : 1;
  g_want[i] = (t + 10000u) | 1u;
}

/* ---- the driving lock ------------------------------------------------------------------------------ */

int drive_lock(char *why, u32 cap)
{
  int s = sig_find("speed"), q = sig_state((u32)s);
  if (V.phase == V_OFF || V.phase == V_CONNECTING || q == Q_NONE || q == Q_UNSUPPORTED) return 0;      /* the speed is not known: the notice at the start covers it */
  if (q == Q_OK && V.now[s].v > 5) { st_copy(why, cap, "The vehicle is moving."); return 1; }
  if (q != Q_OK && V.now[s].ms && V.now[s].v > 5 && !V.parked) { st_copy(why, cap, "The vehicle was moving when its speed was last read."); return 1; }
  return 0;
}

/* ---- connecting -------------------------------------------------------------------------------------- */

int module_add(const char *code, const char *name, const char *what, const char *basis, u32 address)
{
  module *m;
  u32 i;
  for (i = 0; i < V.mods; i++) if (V.mod[i].address == address) return (int)i;
  if (V.mods >= MODS_MAX) return -1;
  m = &V.mod[V.mods];
  memset(m, 0, sizeof *m);
  st_copy(m->code, sizeof m->code, code);
  st_copy(m->name, sizeof m->name, name);
  m->what = what; m->basis = basis; m->address = address;
  return (int)V.mods++;
}

/* which live parameters the module offers: 00, and then 20, 40 ... as long as the one before says there are more */
static int read_offers(module *m)
{
  u8 d[8];
  u32 n = 0, base, i, any = 0;
  for (base = 0; base < 0x100; base += 0x20) {
    int rc;
    if (base && !(m->pids[(base - 1) >> 3] & 1)) break;
    rc = ask_live(m, (u8)base, d, sizeof d, &n);
    if (rc == LK_LOST || rc == LK_STOPPED) return rc;
    if (rc || n < 4) break;
    for (i = 0; i < 4; i++) { m->pids[base / 8 + i] = d[i]; any |= d[i]; }
  }
  return any ? LK_OK : LK_SILENT;
}

static void obd_modules(void)
{
  static lk_answers a;
  static const u8 REQ[2] = { 0x01, 0x00 };
  u32 i;
  if (ask(0, REQ, 2, &a)) return;
  for (i = 0; i < a.n; i++) {
    u32 id = a.part[i].from;
    char code[12], name[52];
    int first = id == 0x7E8 || (id & 0xFF) == 0x10, second = id == 0x7E9 || (id & 0xFF) == 0x18;
    st_fmt(code, sizeof code, first ? "ECM-OBD" : second ? "TCM-OBD" : "OBD-%x", id & 0xFFFu);
    st_copy(name, sizeof name, first ? "Engine, legislated OBD data" : second ? "Gearbox, legislated OBD data" : "Legislated OBD data");
    pl_lock();
    module_add(code, name, first ? "The engine. Named by its OBD address, which the standard reserves for it." : second ? "The gearbox. Named by its usual OBD address." : "It answers the legislated OBD requests.",
               "It answered on this vehicle", id);
    pl_unlock();
  }
}

static void connect_now(void)
{
  char why[260];
  int rc, kind = g_cmd_kind;
  u32 i, ip = V.ip;
  u16 port = V.port;
  link_stop(0);
  rc = link_open(kind, ip, port, why, sizeof why);
  if (rc) {
    pl_log("connect: %s", why);
    pl_lock(); V.phase = V_OFF; st_copy(V.message, sizeof V.message, why); pl_unlock();
    return;
  }
  pl_log("connect: open, %s", link_text());
  if (kind == LINK_DOIP && !ip && !S.worked) settings_set("worked", "1");
  if (link_now()->speaks == SPEAKS_OBD) obd_modules();
  V.obd = V.mods;
  for (i = 0; i < MODS && link_now()->modules; i++) {
    pl_lock(); module_add(MOD[i].code, MOD[i].name, MOD[i].what, kind == LINK_SIM ? "Simulated" : MOD[i].basis, MOD[i].address); pl_unlock();
  }
  /* live values come from the engine module, or from the first one that offers any */
  for (i = 0; i < V.mods && V.engine < 0; i++) {
    module *m = &V.mod[i];
    if (link_now()->speaks == SPEAKS_UDS ? !st_eq(m->code, "ECM") : i >= V.obd) continue;
    if (read_offers(m) == LK_OK) { pl_lock(); V.engine = (int)i; m->state = M_OK; pl_unlock(); }
  }
  if (link_stopped() || !link_now()) { link_close(); pl_lock(); V.phase = V_OFF; st_copy(V.message, sizeof V.message, "Stopped."); pl_unlock(); return; }
  if (V.engine >= 0) read_ident(&V.mod[V.engine]);
  pl_lock();
  V.phase = V_ON;
  V.idle_since = 0;
  st_copy(V.message, sizeof V.message, V.engine >= 0 ? "" : "Connected, but no module offers live values.");
  pl_unlock();
  g_all_silent = 0;
  g_tries = 0;
  if (V.engine >= 0 && has_pid(&V.mod[V.engine], 0xA6)) read_pid(0xA6);
  ses_open();
  ses_vehicle();
}

static void forget(void)
{
  u32 i;
  for (i = 0; i < sizeof V.now / sizeof *V.now; i++) memset(&V.now[i], 0, sizeof V.now[i]);
  memset(g_last, 0, sizeof g_last);
  memset(g_misses, 0, sizeof g_misses);
  memset(g_last_did, 0, sizeof g_last_did);
  memset(g_want, 0, sizeof g_want);
  g_next_volts = g_next_did = 0;
  V.mods = V.obd = V.by_address_ok = V.by_address_silent = 0; V.last_kind = 0; V.last_unix = 0; V.engine = -1; V.vin[0] = 0; V.odo = -1; V.parked = 0; V.scan_last = 0;
  g_ring_n = 0;
}

static void let_go(int phase, const char *text)
{
  link_close();
  event_end();
  rec_stop("the connection ended");
  trend_end();
  pl_lock();
  V.phase = phase;
  st_copy(V.message, sizeof V.message, text);
  pl_unlock();
  ses_close();
  pl_log("connection ended: %s", text[0] ? text : "by the user");
}

static void find_now(void)
{
  static doip_found f[8];
  char why[200] = "";
  int n;
  link_stop(0);
  n = doip_search(g_find_ip, f, 8, why, sizeof why);
  pl_lock();
  memcpy(g_found, f, sizeof f);
  g_found_n = n < 0 ? 0 : n;
  st_copy(g_found_why, sizeof g_found_why, n < 0 ? why : "");
  g_finding = 0;
  pl_unlock();
  pl_log("doip search: %d gateway(s) %s", n, why);
}

/* ---- the thread ------------------------------------------------------------------------------------------ */

static u32 gap(void)
{
  static const u32 GAP[3] = { 250, 80, 20 };
  int s = sig_find("speed");
  u32 g = GAP[S.rate > 2 ? 1 : S.rate];
  int moving = sig_state((u32)s) == Q_OK && V.now[s].v > 5;
  if (rec_on()) return g;                              /* somebody asked for a recording: at the rate that is set */
  if ((pl_ticks() - g_ui_seen > 12000u || moving) && g < 200u) g = 200u;      /* in the background: five a second at most */
  return g;
}

static void watch_idle(void)
{
  int r = sig_find("rpm");
  u32 now = pl_ticks();
  int off = g_all_silent > 10 || (V.now[r].q == Q_OK && V.now[r].v < 1) || V.engine < 0;
  if (!off) { V.idle_since = 0; return; }
  if (!V.idle_since) V.idle_since = now ? now : 1;
  if (S.idle_min && V.kind != LINK_SIM && now - V.idle_since > S.idle_min * 60000u) {
    char t[200];
    st_fmt(t, sizeof t, "Disconnected after %u minutes with the engine off, so that the vehicle can go to sleep.", S.idle_min);
    let_go(V_ASLEEP, t);
  }
}

static void worker(void *arg)
{
  (void)arg;
  for (;;) {
    int cmd, scan;
    u32 mod;
    pl_lock();
    cmd = g_cmd; g_cmd = C_NONE;
    scan = cmd == C_NONE && V.phase == V_ON ? g_scan_kind : SCAN_NONE; mod = g_scan_mod;
    if (scan) g_scan_kind = SCAN_NONE;
    pl_unlock();
    if (cmd == C_CONNECT) {
      if (link_now() || ses_now()[0]) let_go(V_CONNECTING, "");      /* also a recording of the head unit alone: sessions are never mixed */
      pl_lock(); forget(); V.phase = V_CONNECTING; V.kind = g_cmd_kind; pl_unlock();
      connect_now();
    } else if (cmd == C_DISCONNECT) { link_stop(0); let_go(V_OFF, ""); }
    else if (cmd == C_FIND) find_now();
    else if (cmd == C_CHECK) check_run();
    else if (cmd == C_SAVE) { link_stop(0); check_save(g_stick, g_files); }
    else if (scan) { link_stop(0); if (scan == SCAN_FIND) scan_find(); else scan_run(scan, mod); }
    else if (V.phase == V_ON) {
      poll_once();
      if (g_all_silent > 5) pl_sleep(g_all_silent > 20 ? 5000 : 1000);     /* nobody answers: back off */
      watch_idle();
      local_values();
      rec_tick();
      pl_sleep(gap());
    } else if (V.phase == V_LOST) {                    /* three more tries, further and further apart */
      u32 now = pl_ticks();
      rec_tick();
      if (!g_tries) { event_trigger("link", "The connection to the vehicle was lost"); link_close(); g_tries = 1; g_next_try = now + 5000; }
      else if ((int)(now - g_next_try) >= 0) {
        char why[260];
        if (g_tries > 3) { let_go(V_OFF, "The connection to the vehicle was lost and could not be made again."); g_tries = 0; }
        else if (link_open(V.kind, V.ip, V.port, why, sizeof why) == 0) {
          pl_lock(); V.phase = V_ON; V.message[0] = 0; pl_unlock();
          g_tries = 0; g_all_silent = 0;
          pl_log("connected again");
        } else { g_next_try = now + 10000u * g_tries; g_tries++; }
      }
      pl_sleep(200);
    } else { local_values(); rec_tick(); pl_sleep(100); }
  }
}

void vehicle_start(void)
{
  V.engine = -1; V.odo = -1;
  if (pl_thread(worker, 0)) pl_log("the vehicle thread could not be started");
}

/* ---- requests from the screen -------------------------------------------------------------------------------- */

const char *vehicle_connect(int kind, const char *ip, u32 port)
{
  u32 a = 0;
  if (kind != LINK_ELM && kind != LINK_DOIP && kind != LINK_SIM) return "Which kind of connection?";
  if (kind == LINK_DOIP && !ip[0]) port = 0;            /* the built-in way: it finds the gateway itself */
  else if (kind != LINK_SIM && (!pl_parse_ip(ip, &a) || !a || (a & 0xff) == 0xff)) return "That is not an address like 192.168.0.10.";
  if (port > 65535 || (!port && kind == LINK_ELM)) return "That is not a port number.";
  pl_lock();
  if (V.phase == V_CONNECTING) { pl_unlock(); return "It is connecting already."; }
  V.ip = a; V.port = (u16)port;
  g_cmd_kind = kind;
  g_cmd = C_CONNECT;
  V.phase = V_CONNECTING; V.message[0] = 0;
  V.scan_stop = 1;
  link_stop(1);
  pl_unlock();
  if (kind != LINK_SIM) {
    char t[12];
    if (kind == LINK_ELM) { settings_set("ip", ip); st_fmt(t, sizeof t, "%u", port); settings_set("port", t); }
    st_fmt(t, sizeof t, "%u", (u32)kind); settings_set("way", t);
  }
  return 0;
}

const char *vehicle_find(const char *ip)
{
  const char *e = 0;
  pl_lock();
  if (!pl_parse_ip(ip, &g_find_ip)) g_find_ip = 0;
  if (V.phase == V_ON || V.phase == V_CONNECTING) e = "Disconnect first.";
  else { g_finding = 1; g_cmd = C_FIND; }
  pl_unlock();
  return e;
}

const char *vehicle_check(const char *stick, int files)
{
  const char *e = 0;
  if (stick && !stick_valid(stick)) return "There is no such USB stick.";
  if (stick && !check_done()) return "There is no result yet.";
  pl_lock();
  if (V.phase == V_ON || V.phase == V_CONNECTING || V.phase == V_LOST) e = "Disconnect first.";
  else if (g_cmd != C_NONE) e = "Something else is being done.";
  else if (stick) { st_copy(g_stick, sizeof g_stick, stick); g_files = files; g_cmd = C_SAVE; }
  else { check_begin(); g_cmd = C_CHECK; }
  pl_unlock();
  return e;
}

void vehicle_disconnect(void)
{
  pl_lock();
  g_cmd = C_DISCONNECT;
  V.scan_stop = 1;
  link_stop(1);
  pl_unlock();
}

const char *vehicle_scan(int kind, u32 mod)
{
  const char *e = 0;
  char why[160];
  pl_lock();
  if (V.phase != V_ON) e = "Connect to the vehicle first.";
  else if (V.scan || g_scan_kind) e = "A scan is running already.";
  else if (kind == SCAN_ONE && mod >= V.mods) e = "Which module?";
  else if (kind != SCAN_QUICK && drive_lock(why, sizeof why)) e = "Only while the vehicle stands still: this asks modules that have to do with driving.";
  else if (kind == SCAN_FIND && V.kind != LINK_DOIP) e = "Only a connection over IP can look for modules by address.";
  else { V.scan_stop = 0; V.scan_done = 0; V.scan_total = 0; V.scan_at[0] = 0; V.scan = kind; g_scan_mod = mod; g_scan_kind = kind; }
  pl_unlock();
  return e;
}

void vehicle_scan_stop(void) { pl_lock(); if (V.scan) { V.scan_stop = 1; link_stop(1); } pl_unlock(); }

/* ---- for the screen ------------------------------------------------------------------------------------------ */

static const char *phase_name(void)
{
  static const char *const N[] = { "off", "connecting", "on", "lost", "asleep" };
  return N[V.phase];
}

static const char *q_name(int q)
{
  static const char *const N[] = { "none", "ok", "stale", "unsupported", "silent", "invalid" };
  return N[q];
}

void vehicle_state_json(st_buf *b)
{
  const lk_adapter *ad = link_now();
  char why[160] = "";
  u32 i, scanned = 0, ok = 0, bad = 0;
  int lock = drive_lock(why, sizeof why);
  u32 at = link_ip() ? link_ip() : V.ip;
  const u8 *ip = (const u8 *)&at;
  for (i = 0; i < V.mods; i++) {
    if (V.mod[i].checked) scanned++;
    if (V.mod[i].state == M_OK) ok++;
    else if (V.mod[i].state == M_SILENT || V.mod[i].state == M_UNREACHED || V.mod[i].state == M_ERROR || V.mod[i].state == M_REFUSED) bad++;
  }
  sb_fmt(b, "\"phase\":\"%s\",\"simulated\":%s,\"message\":", phase_name(), vehicle_simulated() ? "true" : "false");
  sb_json(b, V.message);
  sb_fmt(b, ",\"link\":\"%s\",\"linkName\":", V.kind == LINK_ELM ? "elm" : V.kind == LINK_DOIP ? "doip" : V.kind == LINK_SIM ? "sim" : "");
  sb_json(b, ad ? ad->name : "");
  sb_str(b, ",\"linkText\":"); sb_json(b, ad ? link_text() : "");
  sb_fmt(b, ",\"address\":\"%u.%u.%u.%u:%u\"", (u32)ip[0], (u32)ip[1], (u32)ip[2], (u32)ip[3], V.port ? (u32)V.port : 13400u);
  sb_str(b, ",\"vin\":"); sb_json(b, V.vin);
  sb_str(b, ",\"odo\":"); if (V.odo >= 0) sb_real(b, V.odo, 0); else sb_str(b, "null");
  sb_fmt(b, ",\"requests\":%u,\"failed\":%u,\"refusedByGuard\":%u,\"rtt\":%u", link_count(0), link_count(1), link_count(2), link_count(3));
  sb_fmt(b, ",\"modules\":%u,\"modulesOk\":%u,\"modulesBad\":%u,\"modulesScanned\":%u,\"reachable\":%s", V.mods, ok, bad, scanned, modules_reachable() ? "true" : "false");
  sb_fmt(b, ",\"last\":{\"kind\":\"%s\",\"faults\":%u,\"active\":%u,\"at\":%u}", V.last_kind == SCAN_FULL ? "full" : V.last_kind == SCAN_QUICK ? "quick" : "", V.last_faults, V.last_active, V.last_unix);
  sb_fmt(b, ",\"locked\":%s,\"lockWhy\":", lock ? "true" : "false"); sb_json(b, why);
  sb_fmt(b, ",\"canPark\":%s", lock && sig_state((u32)sig_find("speed")) != Q_OK ? "true" : "false");
  sb_fmt(b, ",\"engineOffS\":%u", V.idle_since ? (pl_ticks() - V.idle_since) / 1000u : 0);
  sb_fmt(b, ",\"scan\":{\"kind\":\"%s\",\"done\":%u,\"total\":%u,\"last\":\"%s\",\"at\":", V.scan == SCAN_FULL ? "full" : V.scan == SCAN_QUICK ? "quick" : V.scan == SCAN_ONE ? "module" : V.scan == SCAN_FIND ? "find" : "",
         V.scan_done, V.scan_total, V.scan_last == 1 ? "done" : V.scan_last == 2 ? "stopped" : V.scan_last == 3 ? "lost" : "");
  sb_json(b, V.scan_at);
  sb_fmt(b, ",\"stopping\":%s,\"file\":", V.scan && V.scan_stop ? "true" : "false"); sb_json(b, V.last_scan);
  sb_str(b, "}");
}

void modules_json(st_buf *b)
{
  static const char *const N[] = { "unknown", "waiting", "busy", "ok", "silent", "unrouted", "unreached", "refused", "error", "skipped" };
  u32 i, k;
  sb_str(b, "{\"modules\":[");
  for (i = 0; i < V.mods; i++) {
    module *m = &V.mod[i];
    sb_fmt(b, "%s{\"index\":%u,\"code\":", i ? "," : "", i); sb_json(b, m->code);
    sb_str(b, ",\"name\":"); sb_json(b, m->name);
    sb_str(b, ",\"what\":"); sb_json(b, m->what);
    sb_str(b, ",\"basis\":"); sb_json(b, m->basis);
    sb_fmt(b, ",\"address\":\"0x%04X\",\"state\":\"%s\",\"rtt\":%u,\"dtcs\":%u,\"checked\":%u,\"live\":%s,\"ident\":[", m->address, N[m->state], m->rtt, m->dtcs, m->checked, (int)i == V.engine ? "true" : "false");
    for (k = 0; k < m->ids; k++) { sb_str(b, k ? ",[" : "["); sb_json(b, m->id[k].label); sb_str(b, ","); sb_json(b, m->id[k].value); sb_str(b, "]"); }
    sb_str(b, "]}");
  }
  sb_fmt(b, "],\"reachable\":%s,\"obd\":%u}", modules_reachable() ? "true" : "false", V.obd);
}

static const char *module_of(u32 address) { u32 i; for (i = 0; i < MODS; i++) if (MOD[i].address == address) return MOD[i].code; return ""; }

/* why a value is not there, in words */
static const char *why_not(u32 i)
{
  if (V.phase != V_ON) return "";
  if (SIG[i].did && !modules_reachable()) return "The modules did not answer at their known addresses, so Volvo's own values cannot be read here.";
  if (SIG[i].did && !S.modules_moving && V.now[i].q != Q_UNSUPPORTED && V.now[sig_find("speed")].v > 1) return "Volvo's own values are read only while the vehicle stands still. The settings can change that.";
  if (SIG[i].did) return V.now[i].q == Q_UNSUPPORTED ? "The module answered, but does not offer this value." : V.now[i].q == Q_SILENT ? "The module does not answer." : "";
  if (V.now[i].q == Q_INVALID) return "The module says that it has no valid value at the moment.";
  if (V.now[i].q == Q_SILENT) return "The module offers this value but does not answer the request for it.";
  return vehicle_offers(i) == 0 ? "This vehicle does not offer this value over its standard diagnostics." : "";
}

static int listed(const char *list, const char *id)
{
  u32 n = st_len(id);
  while (*list) {
    if (st_starts(list, id) && (list[n] == ',' || !list[n])) return 1;
    while (*list && *list != ',') list++;
    if (*list) list++;
  }
  return 0;
}

void signals_json(st_buf *b, const char *only)
{
  u32 i, n = 0, now = pl_ticks();
  sb_str(b, "{\"signals\":[");
  for (i = 0; i < SIGS; i++) {
    const sig_def *s = &SIG[i];
    int q = sig_state(i), offers = vehicle_offers(i);
    char t[60];
    if (only && !listed(only, s->id)) continue;
    if (only) vehicle_want(i);
    if (offers == 0) q = Q_UNSUPPORTED;
    sb_fmt(b, "%s{\"id\":\"%s\",\"q\":\"%s\",\"offered\":%d", n++ ? "," : "", s->id, q_name(q), offers);
    if (q != Q_OK && why_not(i)[0]) { sb_str(b, ",\"why\":"); sb_json(b, why_not(i)); }
    if (V.now[i].ms) {
      sb_str(b, ",\"v\":"); sb_real(b, V.now[i].v, s->dec);
      sb_fmt(b, ",\"age\":%u", (now - V.now[i].ms) / 1000u);
      if (s->labels) { sig_label(s, V.now[i].v, t, sizeof t); sb_str(b, ",\"label\":"); sb_json(b, t); }
    }
    if (!only) {
      sb_str(b, ",\"name\":"); sb_json(b, s->name);
      sb_str(b, ",\"cat\":"); sb_json(b, s->cat);
      sb_str(b, ",\"unit\":"); sb_json(b, s->unit);
      sb_str(b, ",\"text\":"); sb_json(b, s->text);
      sb_fmt(b, ",\"dec\":%u,\"lo\":", (u32)s->dec); sb_real(b, s->lo, 0); sb_str(b, ",\"hi\":"); sb_real(b, s->hi, 0);
      if (s->pid) st_fmt(t, sizeof t, "SAE J1979 parameter %02X", (u32)s->pid);
      else if (s->did) st_fmt(t, sizeof t, "Volvo identifier %04X, from OBDb", (u32)s->did);
      else st_copy(t, sizeof t, s->plus >= 0 ? "Worked out by this app" : !sig_local(i) ? "The OBD adapter" : s->id[0] == 'i' ? "This head unit" : "Measured by this app");
      sb_str(b, ",\"source\":"); sb_json(b, t);
      sb_str(b, ",\"module\":"); sb_json(b, s->did ? module_of(s->to) : sig_local(i) ? (s->id[0] == 'i' ? "IHU" : "") : i != SIG_VOLTS_ADAPTER ? "ECM" : "");
      sb_fmt(b, ",\"every\":%u", (u32)s->every);
    }
    sb_str(b, "}");
  }
  sb_str(b, "]}");
}

/* the last span_s seconds of some values: [[seconds before now, value], ...] for each. At most 240 points each: of every
 * stretch the lowest and the highest, so that a spike is never lost */
void graph_json(st_buf *b, const char *ids, u32 span_s)
{
  u32 i, n = 0, now = pl_ticks(), have = g_ring_n < RING ? g_ring_n : RING, k;
  u32 slot = span_s * 1000u / 120u;
  if (!slot) slot = 1;
  sb_fmt(b, "{\"span\":%u,\"series\":[", span_s);
  for (i = 0; i < SIGS; i++) {
    u32 cur = 0xFFFFFFFFu, count = 0, points = 0;
    double lo = 0, hi = 0, all_lo = 0, all_hi = 0, sum = 0;
    u32 lo_ms = 0, hi_ms = 0;
    if (!listed(ids, SIG[i].id)) continue;
    vehicle_want(i);
    sb_fmt(b, "%s{\"id\":\"%s\",\"points\":[", n++ ? "," : "", SIG[i].id);
    for (k = 0; k <= have; k++) {
      const sample *s = k < have ? &g_ring[(g_ring_n - have + k) % RING] : 0;
      u32 age, at;
      if (s && (s->sig != i || s->q != Q_OK)) continue;
      age = s ? now - s->ms : 0;
      if (s && age > span_s * 1000u) continue;
      at = s ? age / slot : 0xFFFFFFFEu;
      if (at != cur && cur != 0xFFFFFFFFu) {           /* the stretch is complete: its extremes, in the order they came */
        int up = (int)(hi_ms - lo_ms) >= 0;
        sb_str(b, points++ ? ",[" : "["); sb_real(b, -(double)(now - (up ? lo_ms : hi_ms)) / 1000, 2); sb_str(b, ","); sb_real(b, up ? lo : hi, SIG[i].dec); sb_str(b, "]");
        if (lo_ms != hi_ms) { sb_str(b, ",["); sb_real(b, -(double)(now - (up ? hi_ms : lo_ms)) / 1000, 2); sb_str(b, ","); sb_real(b, up ? hi : lo, SIG[i].dec); sb_str(b, "]"); }
      }
      if (!s) break;
      if (at != cur) { cur = at; lo = hi = s->v; lo_ms = hi_ms = s->ms; }
      if (s->v < lo) { lo = s->v; lo_ms = s->ms; }
      if (s->v > hi) { hi = s->v; hi_ms = s->ms; }
      if (!count || s->v < all_lo) all_lo = s->v;
      if (!count || s->v > all_hi) all_hi = s->v;
      sum += s->v; count++;
    }
    sb_fmt(b, "],\"count\":%u", count);
    if (count) { sb_str(b, ",\"min\":"); sb_real(b, all_lo, SIG[i].dec); sb_str(b, ",\"max\":"); sb_real(b, all_hi, SIG[i].dec); sb_str(b, ",\"avg\":"); sb_real(b, sum / count, SIG[i].dec); }
    sb_str(b, "}");
  }
  sb_str(b, "]}");
}

void found_json(st_buf *b)
{
  int i;
  sb_fmt(b, "{\"looking\":%s,\"looked\":%s,\"error\":", g_finding ? "true" : "false", g_found_n >= 0 ? "true" : "false");
  sb_json(b, g_found_why);
  sb_str(b, ",\"gateways\":[");
  for (i = 0; i < g_found_n; i++) {
    const u8 *p = (const u8 *)&g_found[i].ip;
    sb_fmt(b, "%s{\"ip\":\"%u.%u.%u.%u\",\"address\":\"0x%04X\",\"vin\":", i ? "," : "", (u32)p[0], (u32)p[1], (u32)p[2], (u32)p[3], (u32)g_found[i].address);
    sb_json(b, g_found[i].vin);
    sb_str(b, "}");
  }
  sb_str(b, "]}");
}
