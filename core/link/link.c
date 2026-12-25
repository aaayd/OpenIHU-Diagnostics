/* link.c - the open link: one adapter, the guard in front of it, and counters. */
#include "link/link.h"
#include "platform/platform.h"
#include "net/permit.h"

static const lk_adapter *g_ad;
static char g_text[120];
static volatile int g_stop;
static u32 g_count[4], g_ip;

const lk_adapter *link_now(void) { return g_ad; }
const char *link_text(void) { return g_text; }
void link_stop(int on) { g_stop = on; }
int link_stopped(void) { return g_stop; }
u32 link_ip(void) { return g_ad ? g_ip : 0; }
u32 link_count(int what) { return g_count[what & 3]; }

void link_say(const char *fmt, ...)
{
  __builtin_va_list ap;
  __builtin_va_start(ap, fmt);
  st_vfmt(g_text, sizeof g_text, fmt, ap);
  __builtin_va_end(ap);
}

static int open_one(const lk_adapter *a, int kind, u32 ip, u16 port, char *why, u32 cap)
{
  if (kind != LINK_SIM) {                              /* the unit's network framework: needed on a unit, or not; either way the link is tried */
    const u8 *p = (const u8 *)&ip;
    char host[40], no[160];
    st_fmt(host, sizeof host, "%u.%u.%u.%u:%u", (u32)p[0], (u32)p[1], (u32)p[2], (u32)p[3], port ? (u32)port : 13400u);
    if (permit_acquire(host, no, sizeof no)) pl_log("link: going on without the unit's permit: %s", no);
  }
  if (a->open(ip, port, why, cap)) { permit_release(); return -1; }
  g_ad = a; g_ip = ip;
  return 0;
}

/* nothing plugged in: whoever answered the search, then the gateways of the networks this unit is in */
static int open_builtin(char *why, u32 cap)
{
  static doip_found f[8];
  u32 ip[20], gate[10], n = 0, i, k, gates;
  char no[200];
  int found = doip_search(0, f, 8, no, sizeof no);
  for (i = 0; (int)i < found; i++) ip[n++] = f[i].ip;
  gates = doip_hosts(gate, 10);
  for (i = 0; i < gates; i++) { for (k = 0; k < n && ip[k] != gate[i]; k++) {} if (k == n) ip[n++] = gate[i]; }
  if (!n) { st_copy(why, cap, "The head unit has no network to the car at the moment."); return -1; }
  st_copy(why, cap, "The car did not let the head unit in.");
  for (i = 0; i < n && !g_stop; i++) {
    const u8 *p = (const u8 *)&ip[i];
    if (open_one(&adapter_doip, LINK_DOIP, ip[i], 13400, no, sizeof no) == 0) return 0;
    pl_log("built in: %u.%u.%u.%u: %s", (u32)p[0], (u32)p[1], (u32)p[2], (u32)p[3], no);
    if (!i) { st_cat(why, cap, " "); st_cat(why, cap, no); }
  }
  if (g_stop) st_copy(why, cap, "Stopped.");
  return -1;
}

int link_open(int kind, u32 ip, u16 port, char *why, u32 cap)
{
  const lk_adapter *a = kind == LINK_ELM ? &adapter_elm : kind == LINK_DOIP ? &adapter_doip : kind == LINK_SIM ? &adapter_sim : 0;
  link_close();
  g_text[0] = 0;
  memset(g_count, 0, sizeof g_count);
  if (!a) { st_copy(why, cap, "There is no such adapter."); return -1; }
  return kind == LINK_DOIP && !ip ? open_builtin(why, cap) : open_one(a, kind, ip, port, why, cap);
}

void link_close(void)
{
  if (g_ad) { g_ad->close(); permit_release(); }
  g_ad = 0;
}

int link_request(u32 to, const u8 *req, u32 n, lk_answers *out, u32 timeout_ms)
{
  u32 t0 = pl_ticks();
  int rc;
  out->n = out->used = 0;
  if (!guard_allows(req, n)) {
    g_count[2]++;
    pl_log("guard: refused a request that is not a known read: service %02x, %u bytes", n ? (u32)req[0] : 0, n);
    return LK_BLOCKED;
  }
  if (!g_ad) return LK_LOST;
  if (g_stop) return LK_STOPPED;
  rc = g_ad->request(to, req, n, out, timeout_ms);
  g_count[0]++;
  g_count[3] = pl_ticks() - t0;
  if (rc == LK_OK && !out->n) rc = LK_SILENT;
  if (rc != LK_OK) g_count[1]++;
  return rc;
}

int link_volts(double *v) { return g_ad && g_ad->volts && !g_stop ? g_ad->volts(v) : -1; }

int lk_put(lk_answers *a, u32 from, const u8 *p, u32 n)
{
  if (a->n >= 8 || a->used + n > sizeof a->buf) return -1;
  a->part[a->n].from = from; a->part[a->n].at = a->used; a->part[a->n].len = n;
  memcpy(a->buf + a->used, p, n);
  a->used += n;
  a->n++;
  return 0;
}

const u8 *lk_data(const lk_answers *a, u32 i, u32 *len)
{
  *len = i < a->n ? a->part[i].len : 0;
  return i < a->n ? a->buf + a->part[i].at : 0;
}

const char *lk_why(int code)
{
  return code == LK_OK ? "answered" : code == LK_SILENT ? "no answer" : code == LK_LOST ? "the connection was lost"
       : code == LK_BLOCKED ? "refused by this app: not a request that only reads" : code == LK_BAD ? "the answer could not be understood"
       : code == LK_UNROUTED ? "not known to the gateway" : code == LK_UNREACHED ? "known to the gateway, but not reachable"
       : code == LK_STOPPED ? "stopped" : "failed";
}
