/* check.c - what this head unit can reach without anything plugged in, written down in one go.
 *
 * It only looks: it asks the car's gateway who it is and whether it lets the unit in, lists the unit's networks and
 * connections, and reads from the unit's own program files which functions they offer and use. No program of the unit is
 * loaded, started or changed. The VIN is not written down. Runs on the vehicle thread, only while nothing is connected. */
#include "diag/diag.h"
#include "platform/platform.h"
#include "net/permit.h"

#define WHERE "\\check.txt"
#define FILES_MAX 60                                   /* that may be copied to a stick */
static struct { int running, done, saving; char step[80], error[200], saved[120]; st_buf sum; char files[FILES_MAX][200]; u32 n; } C;
static pl_file g_f;
static u32 g_t0, g_seen, g_read, g_names;

static void step(const char *t) { pl_lock(); st_copy(C.step, sizeof C.step, t); pl_unlock(); }
static int late(void) { return link_stopped() || pl_ticks() - g_t0 > 150000u; }
static void out(const char *s) { if (g_f) pl_write(g_f, s, st_len(s)); }
__attribute__((format(printf, 1, 2))) static void line(const char *fmt, ...)
{
  static char t[700];
  __builtin_va_list ap;
  __builtin_va_start(ap, fmt);
  st_vfmt(t, sizeof t - 3, fmt, ap);
  __builtin_va_end(ap);
  st_cat(t, sizeof t, "\r\n");
  out(t);
}
/* also on the screen */
static void say(const char *t) { pl_lock(); sb_str(&C.sum, t); sb_str(&C.sum, "\n"); pl_unlock(); line("%s", t); }
static void ip_text(char *t, u32 cap, u32 ip) { const u8 *p = (const u8 *)&ip; st_fmt(t, cap, "%u.%u.%u.%u", (u32)p[0], (u32)p[1], (u32)p[2], (u32)p[3]); }

/* ---- a program file: a window that moves over it, so that a file of 100 MB costs as little as a small one ---- */
typedef struct { pl_file f; u32 size, at, have; u8 b[16384]; } win;
static const u8 *see(win *w, u32 at, u32 n)            /* n bytes, 0 if they are not there */
{
  int r;
  if (n > 1024 || at > w->size || w->size - at < n) return 0;
  if (at < w->at || at + n > w->at + w->have) {
    if (pl_seek(w->f, at)) return 0;
    r = pl_read(w->f, w->b, sizeof w->b);
    w->at = at; w->have = r > 0 ? (u32)r : 0;
    if (w->have < n) return 0;
  }
  return w->b + (at - w->at);
}
static u32 le32(const u8 *p) { return p ? (u32)p[0] | (u32)p[1] << 8 | (u32)p[2] << 16 | (u32)p[3] << 24 : 0; }
static u32 le16(const u8 *p) { return p ? (u32)p[0] | (u32)p[1] << 8 : 0; }
static void text_at(win *w, u32 at, char *o, u32 cap)
{
  u32 i;
  for (i = 0; i + 1 < cap; i++) { const u8 *p = see(w, at + i, 1); if (!p || *p < 32 || *p > 126) break; o[i] = (char)*p; }
  o[i] = 0;
}

typedef struct { u32 va, size, raw; } sect;
static u32 place(const sect *s, u32 n, u32 rva)        /* where in the file; 0: nowhere */
{
  u32 i;
  for (i = 0; i < n; i++) if (rva >= s[i].va && rva - s[i].va < s[i].size) return s[i].raw + (rva - s[i].va);
  return 0;
}

static int has(const char *name, const char *const *words)
{
  for (; *words; words++) {
    u32 n = st_len(*words);
    const char *p;
    for (p = name; *p; p++) { u32 i; for (i = 0; i < n && st_lower(p[i]) == (*words)[i]; i++) {} if (i == n) return 1; }
  }
  return 0;
}
static const char *const VALUES[] = { "vehicle", "speed", "odomet", "mileage", "battery", "voltage", "fuel", "engine", "coolant", "ignition", "diag", "dtc", "carinfo", "carstat",
  "carsetting", "ambient", "temperature", "gearpos", "drivedist", "servicerem", "maintenance", 0 };
static const char *const FILES_[] = { "victoria", "ivi", "vehicle", "diag", "dimman", "telematic", "ipccomm", "ugw", "commmanager", "communication", "vif", 0 };
static const char *const COMMON[] = { "qt5", "coredll", "msvcr", "icu", "libegl", "libgles", 0 };

/* what a program file offers and uses. whole: every name, else only those that sound like a value of the car */
static void program(win *w, const char *path, int whole)
{
  sect s[24];
  char t[300];
  u32 pe = le32(see(w, 0x3c, 4)), opt, n, i, k, dirs, exp, imp, wide, count, names, hits = 0;
  if (le16(see(w, 0, 2)) != 0x5A4D || le32(see(w, pe, 4)) != 0x4550) return;
  g_read++;
  n = le16(see(w, pe + 6, 2)); if (n > 24) n = 24;
  opt = pe + 24;
  wide = le16(see(w, opt, 2)) == 0x20B;
  dirs = opt + (wide ? 112 : 96);
  for (i = 0; i < n; i++) {
    u32 h = opt + le16(see(w, pe + 20, 2)) + i * 40, vs = le32(see(w, h + 8, 4)), rs = le32(see(w, h + 16, 4));
    s[i].va = le32(see(w, h + 12, 4)); s[i].size = rs && rs < vs ? rs : vs ? vs : rs; s[i].raw = le32(see(w, h + 20, 4));
  }
  exp = place(s, n, le32(see(w, dirs, 4))); imp = place(s, n, le32(see(w, dirs + 8, 4)));
  if (whole) line("\r\n[%s] %u kB", path, w->size / 1024u);
  if (exp) {
    count = le32(see(w, exp + 24, 4)); names = place(s, n, le32(see(w, exp + 32, 4)));
    if (count > 20000) count = 20000;
    for (i = 0; names && i < count && !late(); i++) {
      text_at(w, place(s, n, le32(see(w, names + i * 4, 4))), t, sizeof t);
      if (!t[0] || (!whole && !has(t, VALUES))) continue;
      if (!whole && !hits) line("\r\n[%s] only names that sound like the car's values", path);
      line("  offers %s", t); hits++; g_names += (u32)has(t, VALUES);
    }
  }
  for (i = 0; whole && imp && i < 100 && !late(); i++) {
    u32 d = imp + i * 20, nm = le32(see(w, d + 12, 4)), th = le32(see(w, d, 4)), step_ = wide ? 8 : 4;
    if (!nm) break;
    text_at(w, place(s, n, nm), t, sizeof t);
    line("  uses %s", t);
    if (has(t, COMMON)) continue;
    th = place(s, n, th ? th : le32(see(w, d + 16, 4)));
    for (k = 0; th && k < 1500; k++) {
      u32 v = le32(see(w, th + k * step_, 4)), top = le32(see(w, th + k * step_ + step_ - 4, 4));
      if (!v && !top) break;
      if (top & 0x80000000u) { line("    #%u", v & 0xffffu); continue; }
      text_at(w, place(s, n, v) + 2, t, sizeof t);
      line("    %s", t);
    }
  }
}

typedef struct { const char *dir; int deep; } walk;
static void one_file(void *ctx, const char *name, int isdir)
{
  const walk *at = ctx;
  static win w;
  char p[300];
  u32 n = st_len(name);
  int whole;
  if (late() || g_seen > 6000 || st_len(at->dir) + n > 280) return;
  st_fmt(p, sizeof p, "%s\\%s", at->dir, name);
  if (isdir) {
    walk d = { p, at->deep - 1 };
    if (at->deep > 0 && !st_istarts(name, "0x")) pl_list(p, one_file, &d);      /* 0x...: installed apps */
    return;
  }
  g_seen++;
  if (n < 5 || (!st_ieq(name + n - 4, ".dll") && !st_ieq(name + n - 4, ".exe")) || (has(name, COMMON) && !has(name, FILES_))) return;
  whole = has(name, FILES_);
  w.f = pl_open(p, 0);
  if (!w.f) { if (whole) line("\r\n[%s] is there, but cannot be read as a file", p); return; }
  w.size = pl_size(w.f); w.at = w.have = 0;
  if (whole && C.n < FILES_MAX && w.size < 40u << 20 && st_len(p) < sizeof C.files[0]) st_copy(C.files[C.n++], sizeof C.files[0], p);
  program(&w, p, whole);
  pl_close(w.f);
}

static void folder(void *ctx, const char *name, int isdir) { (void)ctx; if (isdir) line("  \\%s", name); }
static void net_one(void *ctx, const char *name, const char *what, u32 type, const char *ip, const char *mask, const char *gateway)
{
  char t[260];
  (void)ctx; (void)type;
  st_fmt(t, sizeof t, "Network %s (%s): %s, mask %s, gateway %s", name, what, ip, mask, gateway);
  say(t);
}
static void sock_one(void *ctx, int udp, u32 ip, u32 port, u32 to, u32 to_port, u32 state)
{
  char a[20], b[20];
  (void)ctx;
  ip_text(a, sizeof a, ip); ip_text(b, sizeof b, to);
  if (udp) line("  udp %s:%u", a, port); else line("  tcp %s:%u  %s:%u  state %u", a, port, b, to_port, state);
}
static void proc_one(void *ctx, const char *name, u32 id, u32 threads) { (void)ctx; (void)id; line("  %s (%u threads)", name, threads); }

static void gateway(void)
{
  static doip_found f[8];
  static const u16 WHO[] = { 0x1001, 0x1002, 0x1021, 0x1201, 0x1A01, 0x1630 };
  static lk_answers a;
  static const u8 VIN_[3] = { 0x22, 0xF1, 0x90 };
  char why[260], t[420], ip[20];
  u32 hosts[10], i, n, answered = 0;
  int found;
  step("Asking the car's gateway");
  n = doip_hosts(hosts, 10);
  if (!n) say("The unit has no gateway in any network at the moment.");
  found = doip_search(0, f, 8, why, sizeof why);
  if (found < 0) say(why);
  else if (!found) say("Search for a diagnostic gateway: nobody answered.");
  for (i = 0; (int)i < found; i++) { ip_text(ip, sizeof ip, f[i].ip); st_fmt(t, sizeof t, "A diagnostic gateway answered: %s, address 0x%04x.", ip, (u32)f[i].address); say(t); }
  if (late()) return;
  if (link_open(LINK_DOIP, 0, 0, why, sizeof why)) { st_fmt(t, sizeof t, "Diagnostics without an adapter: no. %s", why); say(t); return; }
  ip_text(ip, sizeof ip, link_ip());
  st_fmt(t, sizeof t, "Diagnostics without an adapter: %s let the head unit in (%s).", ip, link_text()); say(t);
  for (i = 0; i < sizeof WHO / sizeof *WHO && !late(); i++) {
    int r = link_request(WHO[i], VIN_, 3, &a, 2000);
    u32 len = 0;
    const u8 *d = r == LK_OK ? lk_data(&a, 0, &len) : 0;
    answered += r == LK_OK;
    line("  module 0x%04x: %s, %u bytes%s", (u32)WHO[i], lk_why(r), len, d && len > 2 && d[0] == 0x7F ? ", a refusal" : "");
  }
  link_close();
  st_fmt(t, sizeof t, "%u of %u modules that were asked answered.", answered, (u32)(sizeof WHO / sizeof *WHO)); say(t);
}

void check_run(void)
{
  static const walk ROOTS[] = { { "\\HDD3\\Qt", 3 }, { "\\SD2", 5 }, { "\\SD", 4 }, { "\\Windows", 0 } };
  char p[300], t[200];
  u32 i;
  link_stop(0);
  pl_lock();
  sb_free(&C.sum); sb_init(&C.sum);
  C.n = 0; C.done = 0; C.error[0] = C.saved[0] = 0; C.running = 1;
  pl_unlock();
  g_t0 = pl_ticks(); g_seen = g_read = g_names = 0;
  st_fmt(p, sizeof p, "%s%s", g_data, WHERE);
  g_f = pl_open(p, 1);
  st_time(t, sizeof t, pl_unix(), 0);
  line("OpenIHU Diagnostics " ST_VERSION ", check of what this unit can reach, %s", t);
  step("Looking at the networks");
  if (pl_adapters(net_one, 0)) say("The unit does not tell its networks.");
  gateway();
  step("Looking at the connections");
  line("\r\nConnections of all programs"); if (pl_sockets(sock_one, 0)) line("  the unit does not tell");
  line("\r\nPrograms that run"); pl_processes(proc_one, 0);
  line("\r\nFolders"); pl_list("\\", folder, 0);
  step("Reading the unit's program files");
  for (i = 0; i < sizeof ROOTS / sizeof *ROOTS && !late(); i++) { walk w = ROOTS[i]; pl_list(w.dir, one_file, &w); }
  st_fmt(t, sizeof t, "%u of the unit's program files read. %u functions in them sound like values of the car.%s", g_read, g_names, late() ? " It was stopped before the end." : ""); say(t);
  if (g_f) { pl_flush(g_f); pl_close(g_f); g_f = 0; }
  pl_log("check: done in %u s", (pl_ticks() - g_t0) / 1000u);
  pl_lock(); C.running = 0; C.done = 1; C.step[0] = 0; pl_unlock();
}

/* onto a stick. files: the program files that were read in full as well, unchanged */
void check_save(const char *stick, int files)
{
  char dir[80], from[300], to[400], a[65], b[65];
  double free_mb = 0, total = 0;
  const char *bad = 0, *n;
  u32 i, copied = 0;
  pl_lock(); C.saving = 1; C.error[0] = C.saved[0] = 0; st_copy(C.step, sizeof C.step, "Writing to the stick"); pl_unlock();
  st_fmt(from, sizeof from, "\\%s", stick);
  st_fmt(dir, sizeof dir, "\\%s\\OpenIHU-Diagnostics\\check", stick);
  if (!stick_valid(stick) || pl_space(from, &free_mb, &total)) bad = "That stick cannot be used.";
  else if (free_mb < 5) bad = "The stick is full.";
  else if (pl_mkdirs(dir)) bad = "The stick could not be written. It may be write-protected.";
  if (!bad) {
    st_fmt(from, sizeof from, "%s%s", g_data, WHERE); st_fmt(to, sizeof to, "%s%s", dir, WHERE);
    if (pl_copy(from, to) || sha256_file(from, a, 0, 0) || sha256_file(to, b, 0, 0) || !st_eq(a, b)) bad = "The result could not be written to the stick.";
  }
  for (i = 0; !bad && files && i < C.n && !link_stopped(); i++) {
    for (n = C.files[i] + st_len(C.files[i]); n > C.files[i] && n[-1] != '\\'; n--) {}
    st_fmt(to, sizeof to, "%s\\%u-%s", dir, i + 1, n);
    if (pl_copy(C.files[i], to) || sha256_file(C.files[i], a, 0, 0) || sha256_file(to, b, 0, 0) || !st_eq(a, b)) { pl_delete(to); bad = "Not every file fitted on the stick or could be read. The result itself is there."; }
    else copied++;
  }
  pl_lock();
  C.saving = 0; C.step[0] = 0;
  st_copy(C.error, sizeof C.error, bad ? bad : "");
  if (!bad) st_fmt(C.saved, sizeof C.saved, "OpenIHU-Diagnostics/check%s%s", copied ? ", with the program files" : "", "");
  pl_unlock();
}

void check_begin(void) { C.running = 1; C.done = 0; st_copy(C.step, sizeof C.step, "Starting"); }      /* so that the screen knows at once */
int check_done(void) { return C.done && !C.running; }

void check_json(st_buf *b)
{
  sb_fmt(b, "{\"running\":%s,\"done\":%s,\"saving\":%s,\"files\":%u,\"step\":", C.running ? "true" : "false", C.done ? "true" : "false", C.saving ? "true" : "false", C.n);
  sb_json(b, C.step); sb_str(b, ",\"error\":"); sb_json(b, C.error); sb_str(b, ",\"saved\":"); sb_json(b, C.saved);
  sb_str(b, ",\"text\":"); sb_json(b, C.sum.p ? C.sum.p : ""); sb_str(b, "}");
}
