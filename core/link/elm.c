/* elm.c - a Wi-Fi OBD adapter that speaks the ELM327 command set over TCP.
 *
 * It is used in two ways. The legislated OBD requests go to everyone on the vehicle's CAN bus. Single modules are asked
 * by their address with 29-bit identifiers: request 1DD0<address>, answer 1EC02E80 + (address - 1601) * 2000, all in
 * hexadecimal. That scheme is known from public recordings of cars of this platform (docs/sources.md), not from Volvo.
 *
 * The adapter is on the vehicle's OBD connector, and the head unit reaches it over Wi-Fi. Headers are switched on, so
 * that each answer can be told by the module it came from, and the frames of long answers are put together here
 * (ISO 15765-2) for each module by itself, as those of several modules may come mixed. Only CAN is supported, which
 * is what every car this app is for has. The AT commands sent are the fixed ones below: they set up the adapter. */
#include "link/link.h"
#include "platform/platform.h"

static int g_s = -1;
static int g_id_digits;                                /* of the OBD answers. 3: 11-bit identifiers, 8: 29-bit */
static char g_proto;                                   /* the vehicle's protocol for OBD, as the adapter numbers them */
static u32 g_to;                                       /* what the adapter is set up for: 0 OBD, else a module */
static char g_in[12288];

/* sends a line and reads up to the prompt; the length, or LK_... */
static int talk(const char *cmd, u32 timeout_ms)
{
  char line[64];
  u32 n = 0, t0;
  int len = st_fmt(line, sizeof line, "%s\r", cmd);
  if (g_s < 0) return LK_LOST;
  while (pl_recv(g_s, g_in, sizeof g_in, 0) > 0) {}    /* what a late answer left behind */
  if (pl_send(g_s, line, (u32)len)) return LK_LOST;
  for (t0 = pl_ticks(); ; ) {
    int r;
    if (link_stopped()) {                              /* any character makes the adapter stop; its prompt is then awaited */
      pl_send(g_s, "\r", 1);
      r = pl_recv(g_s, g_in, sizeof g_in - 1, 500);
      return LK_STOPPED;
    }
    if (pl_ticks() - t0 > timeout_ms) return LK_SILENT;
    r = pl_recv(g_s, g_in + n, (u32)(sizeof g_in - 1 - n), 100);
    if (r == -2) continue;
    if (r <= 0) return LK_LOST;
    n += (u32)r;
    g_in[n] = 0;
    if (g_in[n - 1] == '>' || st_find(g_in, ">")) break;
    if (n >= sizeof g_in - 1) return LK_BAD;
  }
  return (int)n;
}

/* the next line without spaces and the prompt; 0 at the end */
static const char *next_line(const char **p, char *out, u32 cap)
{
  u32 n = 0;
  while (**p == '\r' || **p == '\n' || **p == '>' || **p == ' ' || (**p && (u8)**p < 32)) (*p)++;
  if (!**p) return 0;
  for (; **p && **p != '\r' && **p != '\n' && **p != '>'; (*p)++) if (**p != ' ' && n + 1 < cap) out[n++] = **p;
  out[n] = 0;
  return out;
}

static int said(const char *what) { return st_find(g_in, what) != 0; }

static int elm_open(u32 ip, u16 port, char *why, u32 cap)
{
  static const char *const SETUP[] = { "ATE0", "ATL0", "ATS0", "ATH1", "ATAT1", "ATST64" };
  char who[60], line[80], reason[200];
  const char *p;
  u32 i;
  int r;
  if (pl_allow_out(ip, port, 0)) pl_log("elm: the firewall rule could not be set; trying all the same");
  g_s = pl_connect(ip, port, 6000, reason, sizeof reason);
  if (g_s < 0) { st_fmt(why, cap, "The adapter could not be reached. %s", reason); pl_allow_end(); return -1; }
  talk("ATZ", 5000);                                   /* a restart: some adapters answer late or with noise */
  pl_sleep(300);
  r = talk("ATI", 3000);
  who[0] = 0;
  for (p = g_in; r > 0 && next_line(&p, line, sizeof line); ) if (!st_ieq(line, "ATI")) st_copy(who, sizeof who, line);
  if (r <= 0 || !who[0]) { st_copy(why, cap, "Something answers at that address, but not as an ELM327 adapter does."); goto no; }
  for (i = 0; i < sizeof SETUP / sizeof *SETUP; i++) {
    r = talk(SETUP[i], 2000);
    if (r > 0 && said("OK")) continue;
    if (i >= 4) continue;                              /* timing: a clone that lacks it works all the same */
    st_fmt(why, cap, "The adapter (%s) did not accept %s, which this app needs.", who, SETUP[i]);
    goto no;
  }
  talk("ATSP0", 2000);
  r = talk("0100", 15000);                             /* makes it look for the vehicle's protocol */
  if (r == LK_STOPPED) { st_copy(why, cap, "Stopped."); goto no; }
  if (r <= 0 || said("UNABLE") || said("NO DATA") || said("NODATA") || said("ERROR")) {
    st_fmt(why, cap, "The adapter (%s) works, but the vehicle did not answer it. Switch the ignition on and check that it is seated in the OBD connector.", who);
    goto no;
  }
  r = talk("ATDPN", 2000);
  p = g_in;
  if (r <= 0 || !next_line(&p, line, sizeof line)) { st_copy(why, cap, "The adapter did not say which protocol the vehicle uses."); goto no; }
  p = line[0] == 'A' && line[1] ? line + 1 : line;     /* A6: 6, found by itself */
  g_proto = *p; g_to = 0;
  if (*p == '6' || *p == '8') g_id_digits = 3;
  else if (*p == '7' || *p == '9') g_id_digits = 8;
  else { st_fmt(why, cap, "The vehicle uses OBD protocol %s, and this app supports CAN only.", p); goto no; }
  link_say("%s, CAN %s, %s", who, g_id_digits == 3 ? "11 bit" : "29 bit", *p == '6' || *p == '7' ? "500 kbit/s" : "250 kbit/s");
  return 0;
no:
  pl_closesock(g_s);
  g_s = -1;
  pl_allow_end();
  return -1;
}

static void elm_close(void)
{
  if (g_s >= 0) { link_stop(0); talk("ATPC", 500); pl_closesock(g_s); }      /* protocol close: the adapter leaves the bus alone */
  g_s = -1;
  pl_allow_end();
}

typedef struct { u32 from, want, have; u8 next, data[1024]; } joint;

static int set(const char *fmt, u32 v)
{
  char cmd[32];
  int r;
  st_fmt(cmd, sizeof cmd, fmt, v);
  r = talk(cmd, 1500);
  return r < 0 ? r : said("OK") ? LK_OK : LK_BAD;
}

/* sets the adapter up for one module, or back for OBD. ATTP changes the protocol without writing it to the adapter's memory */
static int aim(u32 to)
{
  int r = LK_OK;
  char tp[8];
  if (to == g_to) return LK_OK;
  if (to) {
    if (!g_to) {
      if (g_proto != '7') r = set("ATTP7", 0);
      if (!r) r = set("ATCP1D", 0);
      if (!r) r = set("ATFCSD300000", 0);              /* flow control: send everything, without pauses */
    }
    g_to = 0xFFFFFFFFu;                                /* half way: whatever comes next sets it all again */
    if (!r) r = set("ATSHD0%04X", to);
    if (!r) r = set("ATCRA%08X", 0x1EC02E80u + ((to - 0x1601u) << 13));
    if (!r) r = set("ATFCSH1DD0%04X", to);
    if (!r) r = set("ATFCSM1", 0);
  } else {
    g_to = 0xFFFFFFFFu;
    r = set("ATFCSM0", 0);
    if (!r) r = set("ATAR", 0);                        /* listens to the usual answers again */
    if (!r && g_proto != '7') { st_fmt(tp, sizeof tp, "ATTP%c", g_proto); r = set(tp, 0); }
    if (!r && g_id_digits == 8) { r = set("ATCP18", 0); if (!r) r = set("ATSHDB33F1", 0); }
    else if (!r) r = set("ATSH7DF", 0);
  }
  if (!r) g_to = to;
  return r;
}

static int elm_send(u32 to, const u8 *req, u32 n, lk_answers *out, u32 timeout_ms);

static int elm_request(u32 to, const u8 *req, u32 n, lk_answers *out, u32 timeout_ms)
{
  int r = aim(to), tries;
  u32 k, wait;
  if (r) return r;
  for (tries = 0; ; tries++) {
    const u8 *d;
    r = elm_send(to, req, n, out, timeout_ms);
    if (!to || r) return r;
    d = lk_data(out, 0, &k);
    if (!(k >= 3 && d[0] == 0x7F && d[2] == 0x78)) return r;
    if (tries == 3) return LK_SILENT;
    /* "wait": the adapter does not go on listening, so the same read is asked again a little later */
    out->n = out->used = 0;
    for (wait = 0; wait < 5 && !link_stopped(); wait++) pl_sleep(100);
  }
}

static int elm_send(u32 to, const u8 *req, u32 n, lk_answers *out, u32 timeout_ms)
{
  static joint J[4];
  char cmd[32], line[80];
  const char *p;
  u32 nj = 0, i, frames = 0;
  int r, digits = to ? 8 : g_id_digits;
  st_hex(cmd, req, n < 12 ? n : 12);
  r = talk(cmd, timeout_ms < 1500 ? 1500 : timeout_ms);
  if (r < 0) return r;
  for (p = g_in; next_line(&p, line, sizeof line); ) {
    u8 f[8];
    u32 id = 0, k = 0, len = st_len(line), kind;
    joint *j = 0;
    if (st_istarts(line, "NODATA")) return LK_SILENT;
    if (st_istarts(line, "UNABLE") || st_find(line, "ERROR") || st_istarts(line, "STOPPED") || st_istarts(line, "BUFFER") || line[0] == '?') return LK_BAD;
    if (len < (u32)digits + 4 || ((len - (u32)digits) & 1)) continue;
    for (i = 0; i < (u32)digits; i++) { if (st_hexval(line[i]) < 0) break; id = id << 4 | (u32)st_hexval(line[i]); }
    if (i < (u32)digits) continue;                /* SEARCHING... and the like */
    for (; line[i] && k < 8; i += 2) {
      if (st_hexval(line[i]) < 0 || st_hexval(line[i + 1]) < 0) break;
      f[k++] = (u8)(st_hexval(line[i]) << 4 | st_hexval(line[i + 1]));
    }
    if (line[i] || k < 2) continue;
    if (to) id = to;                                   /* only this module's answers get past the adapter's filter */
    frames++;
    kind = f[0] >> 4;
    if (kind == 0) {                                   /* a single frame */
      u32 m = f[0] & 15;
      if (m && m < k) lk_put(out, id, f + 1, m);
    } else if (kind == 1 && k == 8 && nj < 4) {        /* the first of several */
      j = &J[nj++];
      j->from = id; j->want = (u32)(f[0] & 15) << 8 | f[1]; j->have = 6; j->next = 1;
      if (j->want > sizeof j->data) { nj--; continue; }
      memcpy(j->data, f + 2, 6);
    } else if (kind == 2) {                            /* one more of them, in turn */
      for (i = 0; i < nj; i++) if (J[i].from == id && J[i].have < J[i].want) j = &J[i];
      if (!j) continue;
      if ((f[0] & 15) != j->next) { j->from = 0xFFFFFFFFu; continue; }      /* a frame is missing: the answer is worth nothing */
      j->next = (j->next + 1) & 15;
      for (i = 1; i < k && j->have < j->want; i++) j->data[j->have++] = f[i];
    }
  }
  for (i = 0; i < nj; i++) if (J[i].from != 0xFFFFFFFFu && J[i].have >= J[i].want) lk_put(out, J[i].from, J[i].data, J[i].want);
  return out->n ? LK_OK : frames ? LK_BAD : LK_SILENT;
}

static int elm_volts(double *v)
{
  char line[40];
  const char *p = g_in;
  if (talk("ATRV", 1500) <= 0) return -1;
  while (next_line(&p, line, sizeof line)) if (st_isdigit(line[0]) && st_find(line, ".")) {
    *v = st_atof(line);
    return *v > 3 && *v < 40 ? 0 : -1;
  }
  return -1;
}

const lk_adapter adapter_elm = { "elm", "Wi-Fi OBD adapter", LINK_ELM, SPEAKS_OBD, 1, elm_open, elm_close, elm_request, elm_volts };
