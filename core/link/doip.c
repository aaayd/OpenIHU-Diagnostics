/* doip.c - diagnostics over IP, ISO 13400-2: the search for a gateway, one TCP connection to it, and UDS requests
 * to modules by their logical address. Nothing is asked of the gateway that opens anything up: it either accepts an
 * ordinary tester or the connection ends there, and what it said is shown. */
#include "link/link.h"
#include "platform/platform.h"

#define DOIP_PORT 13400
#define TESTER 0x0E80u                                 /* the first of the addresses that ISO 13400 sets aside for external testers */
static int g_s = -1;
static u32 g_gate;                                     /* the gateway's own address */

static void head(u8 *h, u32 type, u32 len)
{
  h[0] = 0x02; h[1] = 0xFD; h[2] = (u8)(type >> 8); h[3] = (u8)type;
  h[4] = (u8)(len >> 24); h[5] = (u8)(len >> 16); h[6] = (u8)(len >> 8); h[7] = (u8)len;
}

static u32 be16(const u8 *p) { return (u32)p[0] << 8 | p[1]; }

/* ---- who could be asked: the gateways of the networks this unit is in. In the car's own network (198.18.x.x) that is
 * the connectivity module; SPAppstore's log from a car has it at 198.18.32.1. */
typedef struct { u32 *ip; u32 n, cap; } hosts;

static void host_add(hosts *h, u32 ip)
{
  u32 i;
  if (!ip || ip == 0xFFFFFFFFu) return;
  for (i = 0; i < h->n; i++) if (h->ip[i] == ip) return;
  if (h->n < h->cap) h->ip[h->n++] = ip;
}

static void host_one(void *ctx, const char *name, const char *what, u32 type, const char *ip, const char *mask, const char *gateway)
{
  hosts *h = ctx;
  u32 g;
  (void)name; (void)what; (void)type; (void)ip; (void)mask;
  if (pl_parse_ip(gateway, &g)) host_add(h, g);
}

u32 doip_hosts(u32 *ip, u32 cap)
{
  hosts h = { ip, 0, cap };
  pl_adapters(host_one, &h);
#ifdef ST_IHU
  { u32 a; if (pl_parse_ip("198.18.32.1", &a)) host_add(&h, a); }
#endif
  return h.n;
}

int doip_search(u32 also, doip_found *f, u32 cap, char *why, u32 whycap)
{
  u8 q[8], b[256];
  u32 n = 0, t0, from = 0, i, k, bad = 0, to[12], tos;
  int s, r;
  if (pl_allow_out(0, DOIP_PORT, 1)) pl_log("doip: the firewall rule for the search could not be set; trying all the same");
  s = pl_udp_open();
  if (s < 0) { pl_allow_end(); st_copy(why, whycap, "This unit's network cannot send the search."); return -1; }
  to[0] = 0xFFFFFFFFu;                                 /* everyone on this network */
  tos = 1 + doip_hosts(to + 1, 8);
  if (also) to[tos++] = also;
  for (r = -1, k = 0; k < 2; k++) {                    /* vehicle identification request: with version 2, and with FF, "any", as recorded testers send it */
    head(q, 0x0001, 0);
    if (k) { q[0] = 0xFF; q[1] = 0x00; }
    for (i = 0; i < tos; i++) if (!pl_udp_send(s, to[i], DOIP_PORT, q, 8)) r = 0;
  }
  if (r) {
    pl_closesock(s);
    pl_allow_end();
    st_copy(why, whycap, "The search could not be sent: there is no network, or the head unit's firewall did not permit it.");
    return -1;
  }
  for (t0 = pl_ticks(); pl_ticks() - t0 < 2500 && !link_stopped() && n < cap; ) {
    r = pl_udp_recv(s, b, sizeof b, &from, 250);
    if (r == -2) continue;
    if (r < 0) { if (++bad > 20) break; pl_sleep(20); continue; }      /* "nobody there" from one address says nothing about the others */
    if (r < 8 + 32 || (u8)(b[0] ^ b[1]) != 0xFF || be16(b + 2) != 0x0004) continue;     /* vehicle announcement */
    for (i = 0; i < n; i++) if (f[i].ip == from) break;
    if (i < n) continue;
    f[n].ip = from;
    for (i = 0; i < 17; i++) f[n].vin[i] = b[8 + i] > 32 && b[8 + i] < 127 ? (char)b[8 + i] : '?';
    f[n].vin[17] = 0;
    f[n].address = (u16)be16(b + 25);
    n++;
  }
  pl_closesock(s);
  pl_allow_end();
  return (int)n;
}

static int get(u8 *p, u32 n, u32 t0, u32 timeout_ms)
{
  while (n) {
    int r;
    if (link_stopped()) return LK_STOPPED;
    if (pl_ticks() - t0 > timeout_ms) return LK_SILENT;
    r = pl_recv(g_s, p, n, 100);
    if (r == -2) continue;
    if (r <= 0) return LK_LOST;
    p += r; n -= (u32)r;
  }
  return LK_OK;
}

/* the next message: its type, or LK_...; what does not fit is an error, as nothing asked for is that long */
static int message(u8 *b, u32 cap, u32 *len, u32 t0, u32 timeout_ms)
{
  u8 h[8];
  int r = get(h, 8, t0, timeout_ms);
  if (r) return r;
  *len = be16(h + 4) << 16 | be16(h + 6);
  if ((u8)(h[0] ^ h[1]) != 0xFF || *len > cap) return LK_LOST;      /* out of step: only a new connection helps */
  r = get(b, *len, pl_ticks(), 2000);
  if (r) return r == LK_SILENT ? LK_LOST : r;
  if (be16(h + 2) == 0x0007) {                         /* alive check: the gateway wants to know if this tester is still there */
    u8 a[10];
    head(a, 0x0008, 2);
    a[8] = (u8)(TESTER >> 8); a[9] = (u8)TESTER;
    if (pl_send(g_s, a, 10)) return LK_LOST;
  }
  return (int)be16(h + 2);
}

static void doip_close(void)
{
  if (g_s >= 0) pl_closesock(g_s);
  g_s = -1;
  pl_allow_end();
}

/* asks to be let in. n: 11 with the maker's four bytes, as recorded from a tester, or 7 without them. 1: not in this form */
static int doip_enter(u32 ip, u16 port, u32 n, char *why, u32 cap)
{
  u8 m[19], b[64];
  char reason[200];
  u32 len = 0, t0;
  int t;
  if (pl_allow_out(ip, port, 0)) pl_log("doip: the firewall rule could not be set; trying all the same");
  g_s = pl_connect(ip, port, 5000, reason, sizeof reason);
  if (g_s < 0) { st_fmt(why, cap, "The vehicle's gateway could not be reached. %s", reason); pl_allow_end(); return -1; }
  memset(m, 0, sizeof m);
  head(m, 0x0005, n);                                  /* routing activation, default type */
  m[8] = (u8)(TESTER >> 8); m[9] = (u8)TESTER;
  t0 = pl_ticks();
  if (pl_send(g_s, m, 8 + n)) { st_copy(why, cap, "The gateway closed the connection at once."); doip_close(); return 1; }
  do t = message(b, sizeof b, &len, t0, 3000); while (t >= 0 && t != 0x0006 && t != 0x0000);
  if (t != 0x0006 || len < 5) {
    st_fmt(why, cap, t < 0 ? "The gateway did not answer the request to open diagnostics: %s." : "The gateway refused the request to open diagnostics.", lk_why(t));
    doip_close();
    return t == LK_STOPPED ? -1 : 1;
  }
  if (b[4] != 0x10) {
    st_fmt(why, cap, "The gateway did not let this app in (routing activation code 0x%02x%s).", (u32)b[4],
           b[4] == 0x04 ? ": it wants authentication" : b[4] == 0x11 ? ": it wants a confirmation in the car" : b[4] == 0x01 ? ": all its connections are in use" : "");
    doip_close();
    return -1;
  }
  g_gate = be16(b + 2);
  link_say("DoIP gateway 0x%04x", g_gate);
  return 0;
}

static int doip_open(u32 ip, u16 port, char *why, u32 cap)
{
  int r;
  if (!port) port = DOIP_PORT;
  r = doip_enter(ip, port, 11, why, cap);
  if (r == 1) r = doip_enter(ip, port, 7, why, cap);
  return r ? -1 : 0;
}

static int doip_request(u32 to, const u8 *req, u32 n, lk_answers *out, u32 timeout_ms)
{
  static u8 b[8300];
  u8 m[32];
  u32 len, t0 = pl_ticks(), waits = 0;
  int t;
  if (g_s < 0) return LK_LOST;
  if (!to || n > 16) return LK_BAD;
  head(m, 0x8001, 4 + n);
  m[8] = (u8)(TESTER >> 8); m[9] = (u8)TESTER; m[10] = (u8)(to >> 8); m[11] = (u8)to;
  memcpy(m + 12, req, n);
  if (pl_send(g_s, m, 12 + n)) return LK_LOST;
  for (;;) {
    t = message(b, sizeof b, &len, t0, timeout_ms);
    if (t < 0) return t;
    if (t == 0x0000) return LK_BAD;
    if (t == 0x8003 && len >= 5 && be16(b) == to) return b[4] == 0x03 ? LK_UNROUTED : b[4] == 0x06 ? LK_UNREACHED : LK_BAD;
    if (t != 0x8001 || len < 5 || be16(b) != to) continue;       /* 8002 says only that the request was passed on */
    if (len >= 7 && b[4] == 0x7F && b[5] == req[0] && b[6] == 0x78) {      /* "wait": the module needs longer */
      if (++waits > 10) return LK_SILENT;
      t0 = pl_ticks(); timeout_ms = 5000;
      continue;
    }
    if (b[4] != (u8)(req[0] + 0x40) && !(b[4] == 0x7F && b[5] == req[0])) continue;      /* a late answer to something else */
    if (b[4] != 0x7F && n == 3 && req[0] == 0x22 && (len < 7 || b[5] != req[1] || b[6] != req[2])) continue;
    lk_put(out, to, b + 4, len - 4);
    return LK_OK;
  }
}

const lk_adapter adapter_doip = { "doip", "Diagnostics over IP", LINK_DOIP, SPEAKS_UDS, 1, doip_open, doip_close, doip_request, 0 };
