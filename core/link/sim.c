/* sim.c - the simulated vehicle, for trying the app without one and for the tests.
 *
 * It answers the same raw requests as a vehicle would, so everything after it is the real thing. What it says is made
 * up, and everything it leads to is marked as simulated. The port number chooses what happens:
 *   0  parked, engine running        1  driving        2  parked; after a minute a new fault and a falling voltage */
#include "link/link.h"
#include "platform/platform.h"
#include "diag/diag.h"

#define A_ECM 0x1630u
#define A_TCM 0x1632u
#define A_CEM 0x1A01u
#define A_BCM 0x1631u
#define A_DIM 0x1801u
#define A_IHU 0x1201u
#define A_TVM 0x1202u
#define A_CCM 0x1A11u
static const u16 FITTED[] = { A_ECM, A_TCM, A_CEM, A_BCM, A_DIM, A_IHU, A_TVM, A_CCM, 0x1C01, 0x1612, 0x1633, 0x1B61, 0x1A12, 0x1A13 };
#define N_FITTED (sizeof FITTED / sizeof *FITTED)

static u32 g_t0, g_last, g_story, g_seed;
static struct { double rpm, speed, load, coolant, oil, boost, want, rail, rail_want, egt, soot, volts, odo; } M;

static double noise(double size) { g_seed = g_seed * 1103515245u + 12345u; return ((double)(g_seed >> 16 & 0x7FFF) / 16384.0 - 1.0) * size; }
static double toward(double v, double to, double rate) { return rate >= 1 ? to : v + (to - v) * rate; }

/* the state moves on by the time that has passed */
static void run(void)
{
  static const short RPM[2][12] = { { 780, 780, 780, 1500, 2200, 1500, 780, 780, 2600, 1200, 780, 780 }, { 780, 1900, 2300, 1700, 1850, 1600, 1650, 1700, 2500, 1900, 1300, 800 } };
  static const u8 SPEED[12] = { 0, 18, 42, 55, 70, 82, 90, 92, 110, 88, 45, 8 }, LOAD[2][12] = { { 17, 17, 17, 30, 42, 25, 17, 17, 48, 20, 17, 17 }, { 18, 72, 78, 55, 60, 48, 40, 42, 88, 12, 8, 15 } };
  u32 now = pl_ticks(), t = (now - g_t0) / 1000u, step = t / 5u % 12u, d = g_story == 1;
  double dt = (now - g_last) / 1000.0;
  if (dt < 0.02) return;
  if (dt > 5) dt = 5;
  g_last = now;
  M.rpm = toward(M.rpm, RPM[d][step], dt * 1.2);
  M.load = toward(M.load, LOAD[d][step], dt * 1.5);
  M.speed = toward(M.speed, d ? SPEED[step] : 0, dt * 0.35);
  M.coolant = toward(M.coolant, 90, dt * 0.012);
  M.oil = toward(M.oil, 97, dt * 0.007);
  M.want = toward(M.want, 101 + M.load * 1.5, dt * 2.5);
  M.boost = toward(M.boost, M.want - (M.load > 60 ? 6 : 0), dt * 1.4);
  M.rail_want = toward(M.rail_want, 30000 + M.load * 1500, dt * 3);
  M.rail = toward(M.rail, M.rail_want, dt * 2.5);
  M.egt = toward(M.egt, 160 + M.load * 5, dt * 0.08);
  M.soot += dt * 0.02; if (M.soot > 100) M.soot = 0;
  M.volts = toward(M.volts, g_story == 2 && t > 60 && t < 100 ? 11.1 : 14.2, dt * 0.5);
  M.odo += M.speed * dt / 3600;
}

static u32 w8(u8 *p, double v) { p[0] = (u8)(v < 0 ? 0 : v > 255 ? 255 : v + 0.5); return 1; }
static u32 w16(u8 *p, double v) { u32 x = v < 0 ? 0 : v > 65535 ? 65535 : (u32)(v + 0.5); p[0] = (u8)(x >> 8); p[1] = (u8)x; return 2; }

/* a live parameter; how many bytes, 0: not offered */
static u32 live(u8 pid, u8 *p)
{
  static const u8 HAVE[] = { 0x01, 0x04, 0x05, 0x0B, 0x0C, 0x0D, 0x0F, 0x10, 0x1F, 0x21, 0x23, 0x2C, 0x2F, 0x30, 0x31, 0x33, 0x42, 0x46, 0x49, 0x5C, 0x5E, 0x61, 0x62, 0x63, 0x69, 0x6D, 0x70, 0x71, 0x77, 0x78, 0x7A, 0x7C, 0x83, 0x85, 0x8B, 0xA6 };
  u32 i, t = (pl_ticks() - g_t0) / 1000u;
  int late = g_story == 2 && t > 60;
  memset(p, 0, 16);
  if (!(pid & 31)) {
    for (i = 0; i < sizeof HAVE; i++) if (HAVE[i] > pid && HAVE[i] <= pid + 32u) p[(HAVE[i] - pid - 1u) >> 3] |= (u8)(0x80u >> ((HAVE[i] - pid - 1u) & 7));
    if (pid < 0xA0) p[3] |= 1;
    return pid <= 0xA0 ? 4 : 0;
  }
  switch (pid) {
  case 0x01: p[0] = late ? 0x83 : 0x02; p[1] = 0x6E; p[2] = 0xEA; p[3] = 0x40; return 4;
  case 0x04: return w8(p, M.load * 2.55);
  case 0x05: return w8(p, M.coolant + 40);
  case 0x0B: return w8(p, M.boost);
  case 0x0C: return w16(p, (M.rpm + noise(6)) * 4);
  case 0x0D: return w8(p, M.speed);
  case 0x0F: return w8(p, 24 + M.load * 0.1 + 40);
  case 0x10: return w16(p, (M.rpm * M.boost / 101 * 0.0165 + noise(0.4)) * 100);
  case 0x1F: return w16(p, t);
  case 0x21: return w16(p, late ? 1 : 0);
  case 0x23: return w16(p, M.rail / 10);
  case 0x2C: return w8(p, (60 - M.load * 0.6) * 2.55);
  case 0x2F: return w8(p, 62 * 2.55);
  case 0x30: return w8(p, 41);
  case 0x31: return w16(p, 1840);
  case 0x33: return w8(p, 101);
  case 0x42: return w16(p, (M.volts + noise(0.03)) * 1000);
  case 0x46: return w8(p, 11 + 40);
  case 0x49: return w8(p, M.load * 2.0);
  case 0x5C: return w8(p, M.oil + 40);
  case 0x5E: return w16(p, (0.6 + M.load * M.rpm * 0.00012) * 20);
  case 0x61: return w8(p, M.load * 0.9 + 125);
  case 0x62: return w8(p, M.load * 0.88 + 125);
  case 0x63: return w16(p, 480);
  case 0x69: p[0] = 0x07; w8(p + 1, (60 - M.load * 0.6) * 2.55); w8(p + 2, (58 - M.load * 0.6) * 2.55); w8(p + 3, 126); return 7;
  case 0x6D: p[0] = 0x07; w16(p + 1, M.rail_want / 10); w16(p + 3, (M.rail + noise(300)) / 10); w8(p + 5, 48 + 40); return 11;
  case 0x70: p[0] = 0x07; w16(p + 1, M.want * 32); w16(p + 3, (M.boost + noise(0.8)) * 32); p[9] = 2; return 10;
  case 0x71: p[0] = 0x03; w8(p + 1, 60 + M.load); w8(p + 2, 58 + M.load); return 6;
  case 0x77: p[0] = 0x01; w8(p + 1, 32 + 40); return 5;
  case 0x78: p[0] = 0x07; w16(p + 1, (M.egt + 40) * 10); w16(p + 3, (M.egt * 0.9 + 40) * 10); w16(p + 5, (M.egt * 0.8 + 40) * 10); return 9;
  case 0x7A: p[0] = 0x01; w16(p + 1, (0.3 + M.rpm * M.boost * 0.0000042 * (1 + M.soot * 0.006)) * 100); return 7;
  case 0x7C: p[0] = 0x03; w16(p + 1, (M.egt * 0.92 + 40) * 10); w16(p + 3, (M.egt * 0.85 + 40) * 10); return 9;
  case 0x83: p[0] = 0x03; w16(p + 1, 90 + M.load * 4); if (t < 40) { p[3] = p[4] = 0xFF; } else w16(p + 3, 12 + M.load * 0.3); return 9;      /* a sensor that is not ready at first */
  case 0x85: p[0] = 0x04; w8(p + 5, 71 * 2.55); return 10;
  case 0x8B: p[0] = 0x73; p[1] = 0; w8(p + 2, M.soot * 2.55); w16(p + 3, 310); w16(p + 5, 412); return 7;
  case 0xA6: { u32 x = (u32)(M.odo * 10); p[0] = (u8)(x >> 24); p[1] = (u8)(x >> 16); p[2] = (u8)(x >> 8); p[3] = (u8)x; return 4; }
  }
  return 0;
}

typedef struct { u16 to; u16 code; u8 ftb, status, after, count; } fault;      /* after: the seconds until it is there, in story 2 */
static const fault FAULT[] = {
  { A_ECM, 0x2463, 0x00, 0x2C, 0, 3 }, { A_ECM, 0x0299, 0x00, 0x28, 0, 1 }, { A_ECM, 0x0087, 0x00, 0xAF, 60, 1 },
  { A_CEM, 0xC198, 0x87, 0x28, 0, 6 },                 /* U0198-87 */
  { A_BCM, 0x4035, 0x31, 0x20, 0, 2 },                 /* C0035-31 */
  { A_CCM, 0x9A12, 0x13, 0x09, 0, 14 } };              /* B1A12-13: the maker's own, without a title */

/* values under Volvo's own identifiers */
static u32 own(u32 to, u32 did, u8 *p)
{
  double ratio = M.speed > 5 ? M.rpm / (M.speed * 21) : 0;
  u32 t = (pl_ticks() - g_t0) / 1000u;
  if (to == A_CEM && did == 0x40CD) return w16(p, (M.volts - 0.05 - 5) * 40);
  if (to == A_CEM && did == 0x4028) return w16(p, 780 + t / 20);
  if (to == A_CEM && did == 0x4090) return w16(p, ((M.volts > 13 ? 9 : -28) + noise(1) + 512) * 16);
  if (to == A_CEM && did == 0x40D3) return w8(p, 17 + 50);
  if (to == A_TCM && did == 0xDA3B) return w16(p, M.oil * 0.85);
  if (to == A_TCM && did == 0xDA85) { p[0] = 0; p[1] = (u8)(M.speed < 5 ? 0 : 1 + M.speed / 14); return 2; }
  if (to == A_TCM && did == 0xDA47) return w16(p, ratio * 1000);
  if (to == A_TCM && did == 0xDA34) return w16(p, ratio * 1000 / 0.244);
  if (to == A_BCM && did == 0xFEE7) { w16(p, 420); w16(p + 2, 424); w16(p + 4, 361); w16(p + 6, 363); return 8; }
  if (to == A_DIM && did == 0x61BB) { u32 x = (u32)M.odo; p[0] = (u8)(x >> 16); p[1] = (u8)(x >> 8); p[2] = (u8)x; return 3; }
  if (to == A_DIM && did == 0xD903) { w16(p, 11230); w16(p + 2, 212); w16(p + 4, 240); return 6; }
  if (to == A_CCM && did == 0x9843) return w8(p, (21.6 + 60) / 0.8);
  return 0;
}

static u32 reply(u32 to, const u8 *q, u32 n, u8 *a)
{
  u32 k = 0, i, t = (pl_ticks() - g_t0) / 1000u, m = 0;
  if (q[0] == 0x22) {
    u32 did = (u32)q[1] << 8 | q[2];
    char text[40] = "";
    a[k++] = 0x62; a[k++] = q[1]; a[k++] = q[2];
    k = own(to, did, a + 3);
    if (k) return 3 + k;
    if (to == A_ECM && did >= 0xF400 && did <= 0xF4FF) { i = live(q[2], a + 3); if (i) return 3 + i; }
    for (i = 0; i < MODS; i++) if (MOD[i].address == to) m = i;
    if (did == 0xF190 && (to == A_ECM || to == A_CEM)) st_copy(text, sizeof text, "SIMULATED00000001");
    else if (did == 0xF197) st_fmt(text, sizeof text, "%s", MOD[m].code);
    else if (did == 0xF187) st_fmt(text, sizeof text, "SIM-%u-PART", 1000u + m);
    else if (did == 0xF191) st_fmt(text, sizeof text, "SIM-%u-HW", 2000u + m);
    else if (did == 0xF188) st_fmt(text, sizeof text, "SIM-%u-SW", 3000u + m);
    else if (did == 0xF189) st_fmt(text, sizeof text, "%u.%u", 1u + m % 3, 10u + m);
    else if (did == 0xF18C) st_fmt(text, sizeof text, "SIMSERIAL%04u", m);
    if (text[0]) { memcpy(a + 3, text, st_len(text)); return 3 + st_len(text); }
    a[0] = 0x7F; a[1] = 0x22; a[2] = 0x31;
    return 3;
  }
  if (q[0] == 0x19 && to != A_DIM) {
    if (q[1] == 0x01 || q[1] == 0x02) {
      a[0] = 0x59; a[1] = q[1]; a[2] = 0xFF; k = 3;
      for (i = 0; i < sizeof FAULT / sizeof *FAULT; i++) {
        const fault *f = &FAULT[i];
        if (f->to != to || !(f->status & q[2]) || (f->after && (g_story != 2 || t < f->after))) continue;
        m++;
        if (q[1] == 0x02) { a[k++] = (u8)(f->code >> 8); a[k++] = (u8)f->code; a[k++] = f->ftb; a[k++] = f->status; }
      }
      if (q[1] == 0x01) { a[k++] = 0x01; a[k++] = 0; a[k++] = (u8)m; }
      return k;
    }
    if ((q[1] == 0x04 || q[1] == 0x06) && n == 6) for (i = 0; i < sizeof FAULT / sizeof *FAULT; i++) {
      const fault *f = &FAULT[i];
      if (f->to != to || f->code != ((u32)q[2] << 8 | q[3]) || f->ftb != q[4]) continue;
      a[0] = 0x59; a[1] = q[1]; a[2] = q[2]; a[3] = q[3]; a[4] = q[4]; a[5] = f->status; k = 6;
      a[k++] = 0x01;
      if (q[1] == 0x06) { a[k++] = f->count; return k; }
      if (to == A_ECM) {                               /* as if it had been set at a higher load */
        a[k++] = 5;
        a[k++] = 0xF4; a[k++] = 0x0C; k += w16(a + k, 1960 * 4);
        a[k++] = 0xF4; a[k++] = 0x0D; k += w8(a + k, 74);
        a[k++] = 0xF4; a[k++] = 0x04; k += w8(a + k, 61 * 2.55);
        a[k++] = 0xF4; a[k++] = 0x05; k += w8(a + k, 88 + 40);
        a[k++] = 0xF4; a[k++] = 0x42; k += w16(a + k, 14080);
      } else { a[k++] = 1; a[k++] = 0xDD; a[k++] = 0x01; a[k++] = 0x01; a[k++] = 0x9A; a[k++] = 0x2C; }
      return k;
    }
  }
  a[0] = 0x7F; a[1] = q[0]; a[2] = to == A_DIM ? 0x33 : 0x11;      /* the display does not let itself be read */
  return 3;
}

static int sim_open(u32 ip, u16 port, char *why, u32 cap)
{
  (void)ip; (void)why; (void)cap;
  g_t0 = g_last = pl_ticks(); g_story = port; g_seed = 7;
  memset(&M, 0, sizeof M);
  M.rpm = 850; M.load = 18; M.coolant = 34; M.oil = 30; M.boost = M.want = 101; M.rail = M.rail_want = 40000; M.egt = 170; M.soot = 58; M.volts = 14.1; M.odo = 84210;
  link_say("simulated vehicle, %s", port == 1 ? "driving" : port == 2 ? "parked, with a fault that appears" : "parked");
  return 0;
}
static void sim_close(void) {}

static int sim_request(u32 to, const u8 *q, u32 n, lk_answers *out, u32 timeout_ms)
{
  static u8 a[300];
  u32 i, k;
  (void)timeout_ms;
  pl_sleep(12);
  run();
  if (to == A_TVM) { pl_sleep(150); return LK_UNREACHED; }
  for (i = 0; i < N_FITTED && FITTED[i] != to; i++) {}
  if (i == N_FITTED) return LK_UNROUTED;
  k = reply(to, q, n, a);
  return lk_put(out, to, a, k) ? LK_BAD : LK_OK;
}

const lk_adapter adapter_sim = { "sim", "Simulated vehicle", LINK_SIM, SPEAKS_UDS, 1, sim_open, sim_close, sim_request, 0 };
